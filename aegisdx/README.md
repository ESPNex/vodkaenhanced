# AegisDX — Video Budget Broker

A `dxgi.dll` proxy that overrides the DXGI video memory budget seen by the
game. It intercepts `QueryVideoMemoryInfo` (the API the layer uses to read the
budget) and reports the budget you configure instead of the real one chosen by
Windows.

Forcing a budget above the real value does not create physical VRAM. When the
game goes past the real budget, Windows quietly moves the excess data to
system RAM (the "spill" visible as Shared memory on the F9 overlay) instead of
rejecting allocations or trimming textures. This is what keeps the game
allocating smoothly — but system RAM is slower than VRAM, so the extra room
can show up as micro-stutter. It is borrowed room, not free speed.

## Configuration (`aegisdx.ini`)

```ini
[budget]
; absolute = force an exact budget (budget_gb / budget_mb)
; boost    = real budget + boost_mb
; off      = pass-through, no override
mode=absolute

; Forced budget (mode=absolute). budget_mb=0 falls back to budget_gb.
budget_gb=5.5
budget_mb=0

; Used with mode=boost (default: +256 MB)
boost_mb=256

; Safety: maximum overshoot above the real budget (MB).
cap_mb=768

; Log to aegisdx.log (1=on, 0=off)
log=1
```

Environment variables override the INI: `AEGISDX_BUDGET_GB`, `AEGISDX_BUDGET_MB`,
`AEGISDX_BOOST_MB`, `AEGISDX_MODE`.

The VODKA launcher configures all of this from **Settings → Advanced → AegisDX
Video Budget Broker** (all 13 launcher locales) and can install or remove the
DLL next to the game executable.

## Install / remove

1. Put `dxgi.dll` and `aegisdx.ini` in the folder of `vodka.exe` (beside the
   executable, never in `System32`), or use the launcher's **Install AegisDX**
   button from the release zip.
2. Start the game normally from the VODKA launcher.
3. Verify: the F9 overlay must show the forced `budget_mb` (e.g. ≈5632 for
   5.5 GB) and `aegisdx.log` must contain
   `hook attivo: QueryVideoMemoryInfo slot 14 (budget reale ... MB)`.

Rollback: delete `dxgi.dll` and `aegisdx.ini` from the game folder (the
launcher's **Remove AegisDX** button does this).

## Limits and what to expect

- Windows fixes the real budget (≈5152 MB on an RTX 4050 Laptop 6 GB).
  Everything AegisDX adds on top lives in system RAM, which is slower.
- 300–400 MB of overshoot is comfortable for regular use. `cap_mb=768` is the
  hard limit: whatever you configure, the proxy never goes past it.
- Moving data to system RAM usually works without crashes. Under very heavy
  pressure a driver reset is still possible — AegisDX lowers that risk, it
  cannot remove it entirely.
- If you notice heavy stutter, lower `budget_gb` (e.g. 5.3) or switch to
  `mode=boost` with `boost_mb=256`.
- Companion settings that pair well: Series S, DLSS Performance, textures one
  or two levels down, Trim to fit.

## Coexistence with other `dxgi.dll` proxies (e.g. Menyoo DX12)

Only one `dxgi.dll` can be primary in a folder. Options:

- **A (recommended):** install the other tool as `version.dll` (Menyoo's
  installer offers this when it detects a third-party `dxgi.dll`).
- **B:** rename this proxy to `dxgi_chain.dll`; it auto-attaches through its
  boot thread once the primary dxgi is loaded (ReShade-style chaining).
- **C:** load the other tool as `mods\MenyooDX12.dll` (less reliable on
  larp-derived builds).

## Build from source

`build.bat` (MSVC or MinGW), or on Linux:

```sh
x86_64-w64-mingw32-gcc -shared -O2 -s -o dxgi.dll dxgi.c
```

The full source is `dxgi.c` (22 forwarder exports + the hook). Antivirus
heuristics sometimes flag proxy DLLs (the same happens to ReShade and
SpecialK); rebuild locally if you prefer a binary you trust.

## Scope

This is meant for personal single-player use on your own machine — please keep
it away from multiplayer or anti-cheat protected games.
