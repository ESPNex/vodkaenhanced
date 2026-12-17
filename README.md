# VODKA Enhanced

**VODKA Enhanced** is a community build of **[VODKA](https://github.com/skuza-oss/vodka)** by skuza — a high-performance standalone Windows x64 D3D12 Xbox Series compatibility layer and desktop launcher. It adds the **AegisDX Video Budget Broker** (launcher panel + `dxgi.dll` budget proxy) and automatic release builds on top of upstream `v0.7.7`. The compatibility layer itself is unchanged.

**This repository and its release archives contain no original game files, game code, game assets, saves, caches, or proprietary SDK binaries.** Supply your own copy of the Xbox Series title. The project is independent of the game's developer and publisher.

## What's new compared to upstream

- **Launcher: AegisDX Video Budget Broker** — a new **Settings → Advanced → AegisDX Video Budget Broker** panel, translated in all 13 launcher locales. Configure mode, forced budget, boost, safety cap and logging; install or remove the bundled proxy with one click.
- **AegisDX `dxgi.dll` budget proxy** — overrides the DXGI video memory budget seen by the game, so the layer stops rejecting allocations and panic-trimming textures under pressure.
- **Automatic release builds** — every `v*` tag builds `vodka.exe`, `vodka-launcher.exe`, `vodka-win64.zip`, `VODKA-Setup.exe` and `SHA256SUMS.txt` with GitHub Actions (`scripts/build-release.ps1`).

## AegisDX in 30 seconds

1. Install with the launcher's **Install AegisDX** button, or copy `aegisdx/dxgi.dll` and `aegisdx/aegisdx.ini` from the release zip next to `vodka.exe` (never into `System32`).
2. Set the budget in **Settings → Advanced → AegisDX Video Budget Broker** (e.g. `Absolute`, `5.5 GB`).
3. Play. The F9 overlay must show the forced `budget_mb` (≈`5632` for 5.5 GB on a 6 GB card whose real budget is `5152`), and `aegisdx.log` must report the hook.

### What it does — and does not do

The real DXGI budget is fixed by Windows (≈5152 MB on an RTX 4050 Laptop 6 GB). AegisDX only changes what the game *reads*. Budget forced above the real value is **not physical VRAM**: WDDM overflows the excess heaps into shared system memory (the "spill" visible as Shared memory on the F9 overlay) instead of rejecting allocations or trimming textures. That overflow runs over PCIe and can produce micro-stutter. Keep regular overshoot at 300–400 MB; `cap_mb=768` is the hard clamp, because the stutter/TDR risk grows sharply beyond it. If stutter gets heavy, lower `budget_gb` (e.g. `5.3`) or switch to `mode=boost` with `boost_mb=256`. Rollback: delete `dxgi.dll` and `aegisdx.ini` from the game folder (or use **Remove AegisDX**).

## Menyoo DX12 — the `dxgi_chain` method

Menyoo DX12 is itself a `dxgi.dll` proxy, so two proxies cannot share the `dxgi.dll` name in one folder. Use the chain method:

1. Install Menyoo DX12 normally and keep **its** `dxgi.dll` in the game folder — Menyoo stays the **primary** proxy.
2. Install AegisDX (launcher button or manual copy), then rename AegisDX's `dxgi.dll` to **`dxgi_chain.dll`** in the same folder. Leave `aegisdx.ini` as it is.
3. Start the game normally from the VODKA launcher. Menyoo loads first and automatically chains `dxgi_chain.dll` at startup (ReShade-style chaining); AegisDX then hooks `QueryVideoMemoryInfo` on top of Menyoo's proxy.
4. Verify both: **F7** opens the Menyoo menu, **F9** shows the forced `budget_mb`, and `aegisdx.log` reports the hook.

Notes:

- The launcher's **Install AegisDX** button installs the plain `dxgi.dll` name; with the chain method, rename the file to `dxgi_chain.dll` after installing (**Remove AegisDX** + **Install AegisDX** restores the plain name).
- Alternative if chaining does not happen (older Menyoo builds): run Menyoo's installer and choose **"Install as version.dll"** — Menyoo becomes `version.dll` and AegisDX keeps the `dxgi.dll` name.
- Diagnose load problems with `menyooStuff\menyoo_proxy.log` (Menyoo) and `aegisdx.log` (budget hook).
- Never run `iex (irm ...)` commands found in GitHub comment sections; that is malicious spam.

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

Environment variables override the INI: `AEGISDX_BUDGET_GB`, `AEGISDX_BUDGET_MB`, `AEGISDX_BOOST_MB`, `AEGISDX_MODE`. Full details in [`aegisdx/README.md`](aegisdx/README.md).

## Downloads

- https://github.com/ESPNex/vodkaenhanced/releases
- `vodka-win64.zip` (portable, includes `aegisdx/`), `VODKA-Setup.exe`, `AegisDX-*-win64.zip` (standalone proxy package) and `SHA256SUMS.txt`. Verify hashes with `Get-FileHash -Algorithm SHA256` before running.

## Building from source

- Launcher tests: `cd launcher && pnpm install && pnpm test` (Node 22+).
- AegisDX proxy: `aegisdx/build.bat` (MSVC/MinGW) or `x86_64-w64-mingw32-gcc -shared -O2 -s -o dxgi.dll aegisdx/dxgi.c`.
- Release packages: `scripts/build-release.ps1` on Windows (also run by CI on every `v*` tag).

Antivirus heuristics sometimes flag proxy DLLs (the same happens to ReShade and SpecialK); the full source is included so you can rebuild the binary yourself.

## Credits

- **[@skuza](https://github.com/skuza-oss)** and the upstream [skuza-oss/vodka](https://github.com/skuza-oss/vodka) community for VODKA.
- AegisDX Video Budget Broker and VODKA Enhanced by **[@ESPNex](https://github.com/ESPNex)**.

Personal single-player use on your own machine only. Do not use with multiplayer or anti-cheat protected games.
