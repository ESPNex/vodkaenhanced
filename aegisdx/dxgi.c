/*
 * ============================================================
 *  AegisDX - Video Budget Broker
 *  Proxy dxgi.dll per l'override del budget DXGI (segmento LOCAL).
 *
 *  Come funziona:
 *   - Si sostituisce a dxgi.dll accanto a vodka.exe (la DLL search
 *     order di Windows cerca la cartella dell'exe per prima).
 *   - Inoltra tutti gli export al vero dxgi.dll di System32.
 *   - Alla creazione della factory DXGI intercetta il vtable di
 *     QueryVideoMemoryInfo e modifica il campo Budget (LOCAL)
 *     restituito al gioco.
 *   - L'allocazione oltre il budget reale viene gestita da WDDM:
 *     le heap eccedenti vengono demote in memoria di sistema
 *     (lo "spill in RAM" automatico). Il cap configurato decide
 *     dove il gioco torna a trimmare.
 *
 *  Config (aegisdx.ini accanto alla DLL, o variabili AEGISDX_*):
 *    [budget]
 *    mode=absolute|boost|off
 *    budget_gb=5.5        (mode=absolute)
 *    budget_mb=5632       (alternativa a budget_gb)
 *    boost_mb=256         (mode=boost)
 *    cap_mb=768           (max overshoot oltre il budget reale)
 *    log=1
 * ============================================================
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#define E_FAIL_HR    ((HRESULT)0x80004005L)
#define E_NOTIMPL_HR ((HRESULT)0x80004001L)
#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE
#endif

/* ---------------- stato globale ---------------- */

static HMODULE g_self;
static HMODULE g_real;
static CRITICAL_SECTION g_logcs;
static int  g_log_on = 1;
static char g_dir[MAX_PATH];
static char g_logpath[MAX_PATH + 32];

enum { MODE_OFF = 0, MODE_ABS = 1, MODE_BOOST = 2 };
static int g_mode = MODE_BOOST;
static unsigned long long g_abs_bytes   = 0;
static unsigned long long g_boost_bytes = 256ull << 20;
static unsigned long long g_cap_bytes   = 768ull << 20;

static void log_line(const char* fmt, ...)
{
    char msg[512], line[600];
    SYSTEMTIME st;
    va_list ap;
    DWORD w;
    HANDLE h;

    if (!g_log_on) return;
    GetLocalTime(&st);
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    snprintf(line, sizeof line, "[%04d-%02d-%02d %02d:%02d:%02d] %s\r\n",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, msg);
    EnterCriticalSection(&g_logcs);
    h = CreateFileA(g_logpath, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        WriteFile(h, line, (DWORD)strlen(line), &w, NULL);
        CloseHandle(h);
    }
    LeaveCriticalSection(&g_logcs);
}

static void load_cfg(void)
{
    char ini[MAX_PATH + 32];
    char buf[64];
    snprintf(ini, sizeof ini, "%s\\aegisdx.ini", g_dir);

    GetPrivateProfileStringA("budget", "mode", "boost", buf, sizeof buf, ini);
    if (lstrcmpiA(buf, "off") == 0)            g_mode = MODE_OFF;
    else if (lstrcmpiA(buf, "absolute") == 0)  g_mode = MODE_ABS;
    else                                       g_mode = MODE_BOOST;

    GetPrivateProfileStringA("budget", "budget_mb", "", buf, sizeof buf, ini);
    if (buf[0]) g_abs_bytes = strtoull(buf, NULL, 10) << 20;

    GetPrivateProfileStringA("budget", "budget_gb", "", buf, sizeof buf, ini);
    if (buf[0]) g_abs_bytes = (unsigned long long)(strtod(buf, NULL) * 1024.0 * 1024.0 * 1024.0);

    GetPrivateProfileStringA("budget", "boost_mb", "", buf, sizeof buf, ini);
    if (buf[0]) g_boost_bytes = strtoull(buf, NULL, 10) << 20;

    GetPrivateProfileStringA("budget", "cap_mb", "", buf, sizeof buf, ini);
    if (buf[0]) g_cap_bytes = strtoull(buf, NULL, 10) << 20;

    GetPrivateProfileStringA("budget", "log", "", buf, sizeof buf, ini);
    if (buf[0]) g_log_on = atoi(buf);

    /* override da variabili d'ambiente */
    if (GetEnvironmentVariableA("AEGISDX_BUDGET_MB", buf, sizeof buf)) {
        g_abs_bytes = strtoull(buf, NULL, 10) << 20; g_mode = MODE_ABS;
    }
    if (GetEnvironmentVariableA("AEGISDX_BUDGET_GB", buf, sizeof buf)) {
        g_abs_bytes = (unsigned long long)(strtod(buf, NULL) * 1024.0 * 1024.0 * 1024.0);
        g_mode = MODE_ABS;
    }
    if (GetEnvironmentVariableA("AEGISDX_BOOST_MB", buf, sizeof buf)) {
        g_boost_bytes = strtoull(buf, NULL, 10) << 20;
        if (g_mode != MODE_ABS) g_mode = MODE_BOOST;
    }
    if (GetEnvironmentVariableA("AEGISDX_MODE", buf, sizeof buf)) {
        if (lstrcmpiA(buf, "off") == 0)           g_mode = MODE_OFF;
        else if (lstrcmpiA(buf, "absolute") == 0) g_mode = MODE_ABS;
        else if (lstrcmpiA(buf, "boost") == 0)    g_mode = MODE_BOOST;
    }
}

/* ---------------- hook QueryVideoMemoryInfo ---------------- */

typedef HRESULT (STDMETHODCALLTYPE *PFN_QVMI)(void* self, unsigned node, int seg, void* pInfo);
typedef HRESULT (STDMETHODCALLTYPE *PFN_ENUMADAPTERS)(void* self, unsigned idx, void** out);
typedef ULONG   (STDMETHODCALLTYPE *PFN_RELEASE)(void* self);

#define MAXHOOK 8
static struct { void** vtbl; PFN_QVMI orig; } g_hooks[MAXHOOK];
static int g_nhooks = 0;
static long g_calls = 0;

static HRESULT STDMETHODCALLTYPE hk_qvmi(void* self, unsigned node, int seg, void* pInfo)
{
    PFN_QVMI orig = NULL;
    void** vtbl;
    int i;
    HRESULT hr;

    if (self) {
        vtbl = *(void***)self;
        for (i = 0; i < g_nhooks; i++)
            if (g_hooks[i].vtbl == vtbl) { orig = g_hooks[i].orig; break; }
    }
    if (!orig) return E_FAIL_HR;

    hr = orig(self, node, seg, pInfo);

    if (SUCCEEDED(hr) && seg == 0 && pInfo && g_mode != MODE_OFF) {
        unsigned long long* p = (unsigned long long*)pInfo;
        unsigned long long real = p[0];
        if (real > (1ull << 20)) {
            unsigned long long fake;
            if (g_mode == MODE_ABS) fake = g_abs_bytes ? g_abs_bytes : real;
            else                    fake = real + g_boost_bytes;
            if (fake > real + g_cap_bytes) fake = real + g_cap_bytes;
            if (fake > real) {
                p[0] = fake;
                if (InterlockedIncrement(&g_calls) <= 3)
                    log_line("QueryVideoMemoryInfo LOCAL: reale=%llu MB -> budget=%llu MB (usage=%llu MB)",
                             real >> 20, fake >> 20, p[1] >> 20);
            }
        }
    }
    return hr;
}

/*
 * Scansione degli slot candidati. L'ordine copre la mappa osservata
 * su Windows 11 build 26300 (QVMI allo slot 14) e la mappa classica
 * dello SDK (QVMI allo slot 15). Gli altri slot della lista sono
 * chiamate innocue con questi argomenti (NULL/0 gestiti dal callee).
 */
static int try_patch(void* adapter)
{
    static const int order[3] = { 14, 15, 13 };
    unsigned char buf[64];
    void** vtbl;
    int k, j;

    if (!adapter) return -1;
    vtbl = *(void***)adapter;
    if (!vtbl) return -1;

    for (j = 0; j < g_nhooks; j++)
        if (g_hooks[j].vtbl == vtbl) return 0; /* gia' patchato */

    for (k = 0; k < 3; k++) {
        int s = order[k];
        PFN_QVMI fn = (PFN_QVMI)vtbl[s];
        HRESULT h0;
        unsigned long long v0;
        if (!fn) continue;
        memset(buf, 0, sizeof buf);
        h0 = fn(adapter, 0, 0, buf);
        v0 = *(unsigned long long*)buf;
        if (SUCCEEDED(h0) && v0 > (256ull << 20) && v0 < (1ull << 42)) {
            DWORD oldp;
            if (g_nhooks >= MAXHOOK) return -1;
            if (!VirtualProtect(&vtbl[s], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldp))
                return -1;
            g_hooks[g_nhooks].vtbl = vtbl;
            g_hooks[g_nhooks].orig = fn;
            g_nhooks++;
            vtbl[s] = (void*)&hk_qvmi;
            VirtualProtect(&vtbl[s], sizeof(void*), oldp, &oldp);
            log_line("hook attivo: QueryVideoMemoryInfo slot %d (budget reale %llu MB)",
                     s, v0 >> 20);
            return s;
        }
    }
    log_line("hook NON installato: QueryVideoMemoryInfo non trovato (mappa sconosciuta)");
    return -1;
}

static void hook_factory(void* factory)
{
    PFN_ENUMADAPTERS enumAdapters;
    PFN_RELEASE release;
    unsigned i;

    if (!factory) return;
    enumAdapters = (PFN_ENUMADAPTERS)(*(void***)factory)[7]; /* IDXGIObject(4)+IUnknown(3) */
    release      = (PFN_RELEASE)(*(void***)factory)[2];

    for (i = 0; i < 8; i++) {
        void* adapter = NULL;
        HRESULT hr = enumAdapters(factory, i, &adapter);
        if (FAILED(hr) || !adapter) break;
        try_patch(adapter);
        if (release) release(adapter);
    }
}

/* ---------------- moduli reali / forwarding ---------------- */

static void ensure_real(void)
{
    char sys[MAX_PATH + 16];
    if (g_real) return;
    GetSystemDirectoryA(sys, MAX_PATH);
    lstrcatA(sys, "\\dxgi.dll");
    g_real = LoadLibraryA(sys);
    if (!g_real) log_line("ERRORE: impossibile caricare %s", sys);
}

typedef INT64 (WINAPI *PFN_ANY)(void*, void*, void*, void*);

static FARPROC get_real(const char* name)
{
    ensure_real();
    return g_real ? GetProcAddress(g_real, name) : NULL;
}

#define STUB(name) \
__declspec(dllexport) INT64 WINAPI name(void* a, void* b, void* c, void* d) \
{ \
    PFN_ANY f = (PFN_ANY)get_real(#name); \
    return f ? f(a, b, c, d) : (INT64)E_NOTIMPL_HR; \
}

/* factory: dopo la creazione si aggancia il vtable degli adapter */
__declspec(dllexport) INT64 WINAPI CreateDXGIFactory(void* riid, void* pp, void* c, void* d)
{
    PFN_ANY f = (PFN_ANY)get_real("CreateDXGIFactory");
    INT64 hr = f ? f(riid, pp, c, d) : (INT64)E_FAIL_HR;
    if (hr >= 0 && pp && *(void**)pp) hook_factory(*(void**)pp);
    return hr;
}

__declspec(dllexport) INT64 WINAPI CreateDXGIFactory1(void* riid, void* pp, void* c, void* d)
{
    PFN_ANY f = (PFN_ANY)get_real("CreateDXGIFactory1");
    INT64 hr = f ? f(riid, pp, c, d) : (INT64)E_FAIL_HR;
    if (hr >= 0 && pp && *(void**)pp) hook_factory(*(void**)pp);
    return hr;
}

__declspec(dllexport) INT64 WINAPI CreateDXGIFactory2(void* flags, void* riid, void* pp, void* d)
{
    PFN_ANY f = (PFN_ANY)get_real("CreateDXGIFactory2");
    INT64 hr = f ? f(flags, riid, pp, d) : (INT64)E_FAIL_HR;
    if (hr >= 0 && pp && *(void**)pp) hook_factory(*(void**)pp);
    return hr;
}

/* firma esatta (7 argomenti) — il forwarding generico a 4 arg non basta */
__declspec(dllexport) INT64 WINAPI DXGID3D10CreateDevice(void* hModule, void* pFactory, void* pAdapter,
                                                         UINT flags, void* pFeatureLevels, UINT nLevels, void* ppDevice)
{
    typedef INT64 (WINAPI *FN)(void*, void*, void*, UINT, void*, UINT, void*);
    FN f = (FN)get_real("DXGID3D10CreateDevice");
    return f ? f(hModule, pFactory, pAdapter, flags, pFeatureLevels, nLevels, ppDevice)
             : (INT64)E_NOTIMPL_HR;
}

/* export inoltrati (firma <= 4 argomenti: il resto e' gestito dal callee) */
STUB(ApplyCompatResolutionQuirking)
STUB(CompatString)
STUB(CompatValue)
STUB(DXGID3D10CreateLayeredDevice)
STUB(DXGID3D10ETWRundown)
STUB(DXGID3D10GetLayeredDeviceSize)
STUB(DXGID3D10RegisterLayers)
STUB(DXGIDeclareAdapterRemovalSupport)
STUB(DXGIDumpJournal)
STUB(DXGIDisableVBlankVirtualization)
STUB(DXGIGetDebugInterface)
STUB(DXGIGetDebugInterface1)
STUB(DXGIReportAdapterConfiguration)
STUB(PIXBeginCapture)
STUB(PIXEndCapture)
STUB(PIXGetCaptureState)
STUB(SetAppCompatStringPointer)
STUB(UpdateHMDEmulationStatus)

/* ---------------- auto-attach (modalita' companion) ----------------
 * Anche quando questo DLL NON e' il dxgi.dll primario (es. rinominato
 * dxgi_chain.dll e catenato da un altro proxy, oppure caricato da
 * mods\), il thread di boot crea una factory propria e patcha lo
 * stesso vtable condiviso del processo: l'hook del budget si attiva
 * comunque.
 */
static DWORD WINAPI boot_thread(LPVOID unused)
{
    /* IID IDXGIFactory1 = 770aae78-f26f-4dba-a829-253c83d1b387 */
    static const GUID iid_factory1 =
        { 0x770aae78, 0xf26f, 0x4dba, { 0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87 } };
    typedef HRESULT (WINAPI *FN1)(const void*, void**);
    typedef ULONG   (STDMETHODCALLTYPE *FNREL)(void*);
    int tries;
    (void)unused;

    for (tries = 0; tries < 20; tries++) {
        ensure_real();
        if (g_real) {
            FN1 f = (FN1)GetProcAddress(g_real, "CreateDXGIFactory1");
            if (f) {
                void* factory = NULL;
                HRESULT hr = f(&iid_factory1, &factory);
                if (SUCCEEDED(hr) && factory) {
                    hook_factory(factory);
                    ((FNREL)(*(void***)factory)[2])(factory);
                }
            }
        }
        if (g_nhooks > 0) return 0;
        Sleep(100);
    }
    if (g_nhooks == 0)
        log_line("auto-attach: hook non installato dopo 2s (vedi log precedenti)");
    return 0;
}

/* ---------------- entry point ---------------- */

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char* slash;
        g_self = h;
        DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_logcs);
        GetModuleFileNameA(h, g_dir, MAX_PATH);
        slash = strrchr(g_dir, '\\');
        if (slash) *slash = 0;
        snprintf(g_logpath, sizeof g_logpath, "%s\\aegisdx.log", g_dir);
        load_cfg();
        log_line("AegisDX Video Budget Broker avviato (pid=%lu)", GetCurrentProcessId());
        if (g_mode == MODE_ABS)
            log_line("config: mode=absolute budget=%llu MB cap=%llu MB",
                     g_abs_bytes >> 20, g_cap_bytes >> 20);
        else if (g_mode == MODE_BOOST)
            log_line("config: mode=boost +%llu MB cap=%llu MB",
                     g_boost_bytes >> 20, g_cap_bytes >> 20);
        else
            log_line("config: mode=off (pass-through)");
    } else if (reason == DLL_PROCESS_DETACH) {
        DeleteCriticalSection(&g_logcs);
    }
    return TRUE;
}
