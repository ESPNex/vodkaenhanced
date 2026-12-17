@echo off
rem ============================================================
rem  AegisDX - build del proxy dxgi.dll (x64)
rem  Richiede MSVC (Developer Command Prompt) oppure MinGW gcc.
rem ============================================================
cd /d "%~dp0"

where cl >nul 2>nul
if %errorlevel%==0 (
  echo [MSVC] Compilo...
  cl /nologo /O2 /LD dxgi.c /link /DEF:dxgi.def /OUT:dxgi.dll user32.lib
  goto fine
)

where gcc >nul 2>nul
if %errorlevel%==0 (
  echo [MinGW] Compilo...
  gcc -shared -O2 -s -o dxgi.dll dxgi.c dxgi.def
  goto fine
)

echo Nessun compilatore trovato.
echo Installa MSVC Build Tools oppure MinGW-w64 e rilancia.
exit /b 1

:fine
if exist dxgi.dll (
  echo Fatto: dxgi.dll
) else (
  echo Build fallita.
  exit /b 1
)
