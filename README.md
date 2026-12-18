# VODKA Enhanced

**VODKA Enhanced** is a community build of **[VODKA](https://github.com/skuza-oss/vodka)** by skuza — a high-performance standalone Windows x64 D3D12 Xbox Series compatibility layer and desktop launcher. It adds the **AegisDX Video Budget Broker** and automatic release builds on top of upstream `v0.7.7`, and changes two stability defaults from upstream (the DLSS Super Resolution feature stays resident, and the frame generation unlocker is opt-in) plus two memory defaults (texture growth is not refused for copy slabs, and binned copy slabs are on). Everything else is upstream `v0.7.7`.

**This repository and its release archives contain no original game files, game code, game assets, saves, caches, or proprietary SDK binaries.** Supply your own copy of the Xbox Series title. The project is independent of the game's developer and publisher.

## What's new compared to upstream

- **AegisDX Video Budget Broker** — a small companion (`dxgi.dll` + `aegisdx.ini`) that adjusts the video memory budget the game reads. It is **fully automatic**: the budget follows what is really in use (NVIDIA driver, DWM, other apps). It is **installed together with VODKA** — nothing extra to set up.
- **Launcher panel** — **Settings → Advanced → AegisDX Video Budget Broker**, translated in all 13 launcher locales, with a single switch for the `aegisdx.log` diagnostics file.
- **Automatic release builds** — every `v*` tag builds `vodka.exe`, `vodka-launcher.exe`, `vodka-win64.zip`, `VODKA-Setup.exe` and `SHA256SUMS.txt` with GitHub Actions (`scripts/build-release.ps1`).
- **Stability and memory defaults** — the DLSS Super Resolution feature stays resident (v0.6.3 behaviour), the frame generation unlocker is opt-in (#3938), texture growth is not refused because copy slabs grew (v0.7.6 rule), and binned copy slabs are on. Every change has an environment switch to restore the upstream behaviour.

## How AegisDX works (in short)

Windows decides how much video memory a game may use — the "DXGI budget" — and that number already moves up and down with what the NVIDIA driver, DWM and other apps actually take. AegisDX changes only the number the game *reads*: it shows about **9% more** than the real budget, with a hard extra limit of **768 MB** (`cap_mb`). Because the base is the live real budget, the number the game sees **adapts automatically** to what is really in use.

The extra room comes in two stages. First there is the free VRAM that typically sits above the budget line (around 350–400 MB on the tested 6 GB GPU — real and fast). Beyond that, when the game goes past the real budget, Windows quietly moves the excess data to system RAM (visible as "Shared memory" in the F9 overlay). This is what stops allocations from being rejected and textures from being trimmed mid-game. The trade-off is that system RAM is slower than VRAM, so you may notice small hitches ("micro-stutter") while the extra room is in use.

### Limits — what to watch

| | Value | Meaning |
|---|---|---|
| Automatic headroom | ≈ 9% of the real budget | Follows real usage (driver, DWM, other apps) |
| Hard cap (`cap_mb`) | 768 MB | AegisDX never adds more than this, whatever happens |
| Signs you went too far | micro-stutter, in rare cases a driver reset | Turn `mode=off` in `aegisdx.ini`, or lower `cap_mb` |

AegisDX cannot raise the hardware limit (5920 MB on an RTX 4050 Laptop 6 GB), and the real budget is not a fixed number — it moves with the driver, DWM and other apps (≈5152 MB on that card in the tested session). AegisDX only changes what the game is told.

Want to go back? Set `mode=off` in `aegisdx.ini`, or delete `dxgi.dll` and `aegisdx.ini` from the VODKA folder.

## In the launcher

**Settings → Advanced → AegisDX Video Budget Broker** shows whether `dxgi.dll` is installed and has one switch: **Write aegisdx.log** (diagnostics, off by default in the panel's saved state, on in the shipped ini). The *Approx. VRAM fit* meter accounts for the automatic budget and labels it `AegisDX budget`. No other configuration is needed — or possible: the budget is automatic by design.

## Menyoo DX12 — the `dxgi_chain` method

Menyoo DX12 is itself a `dxgi.dll` proxy, so two proxies cannot share the `dxgi.dll` name in one folder. Use the chain method:

1. Install Menyoo DX12 normally and keep **its** `dxgi.dll` in the VODKA folder — Menyoo stays the **primary** proxy.
2. Rename AegisDX's `dxgi.dll` to **`dxgi_chain.dll`** in the same folder. Leave `aegisdx.ini` as it is.
3. Start the game normally from the VODKA launcher. Menyoo loads first and automatically chains `dxgi_chain.dll` at startup (ReShade-style chaining); AegisDX then adjusts the budget on top of Menyoo's proxy.
4. Verify both: **F7** opens the Menyoo menu, **F9** shows the adjusted `budget_mb`, and `aegisdx.log` reports the hook.

Notes:

- With the chain method the launcher status may show "dxgi.dll missing" (it checks that exact name) — F9 and `aegisdx.log` show what is really active.
- Alternative if chaining does not happen (older Menyoo builds): run Menyoo's installer and choose **"Install as version.dll"** — Menyoo becomes `version.dll` and AegisDX keeps the `dxgi.dll` name.
- Diagnose load problems with `menyooStuff\menyoo_proxy.log` (Menyoo) and `aegisdx.log` (budget hook).
- A small safety note: comments in GitHub issues promising a one-click fix through `iex (irm ...)` commands are scam posts — best ignored.

## Configuration (`aegisdx.ini`, advanced)

The shipped file needs no editing. The two power-user knobs:

```ini
[budget]
; auto (default) = automatic budget | off = pass-through
mode=auto

; Hard limit on the automatic headroom (MB).
cap_mb=768

; Log to aegisdx.log (1=on, 0=off)
log=1
```

Environment variables override the INI for debugging: `AEGISDX_MODE`, `AEGISDX_CAP_MB`. Full details in [`aegisdx/README.md`](aegisdx/README.md).

## Downloads

- https://github.com/ESPNex/vodkaenhanced/releases
- `VODKA-Setup.exe` or `vodka-win64.zip` (both **include AegisDX** next to `vodka.exe`), plus `AegisDX-*-win64.zip` (standalone proxy package) and `SHA256SUMS.txt`. Verify hashes with `Get-FileHash -Algorithm SHA256` before running.

## Building from source

- Launcher tests: `cd launcher && pnpm install && pnpm test` (Node 22+).
- AegisDX proxy: `aegisdx/build.bat` (MSVC/MinGW) or `x86_64-w64-mingw32-gcc -shared -O2 -s -o dxgi.dll aegisdx/dxgi.c`.
- Release packages: `scripts/build-release.ps1` on Windows (also run by CI on every `v*` tag).

Antivirus heuristics sometimes flag proxy DLLs (the same happens to ReShade and SpecialK); the full source is included so you can rebuild the binary yourself.

## Credits

- **[@skuza](https://github.com/skuza-oss)** and the upstream [skuza-oss/vodka](https://github.com/skuza-oss/vodka) community for VODKA.
- AegisDX Video Budget Broker and VODKA Enhanced by **[@ESPNex](https://github.com/ESPNex)**.

This is meant for personal single-player use on your own machine — please keep it away from multiplayer or anti-cheat protected games.
