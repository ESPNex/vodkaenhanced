# VODKA Enhanced

**VODKA Enhanced** is a community build of **[VODKA](https://github.com/skuza-oss/vodka)** by skuza — a high-performance standalone Windows x64 D3D12 Xbox Series compatibility layer and desktop launcher. It adds the **AegisDX Video Budget Broker** (launcher panel + `dxgi.dll` budget proxy) and automatic release builds on top of upstream `v0.7.7`. The compatibility layer itself is unchanged.

**This repository and its release archives contain no original game files, game code, game assets, saves, caches, or proprietary SDK binaries.** Supply your own copy of the Xbox Series title. The project is independent of the game's developer and publisher.

## What's new compared to upstream

- **Launcher: AegisDX Video Budget Broker** — a new **Settings → Advanced → AegisDX Video Budget Broker** panel, translated in all 13 launcher locales. Configure mode, forced budget, boost, safety cap and logging; install or remove the bundled proxy with one click.
- **AegisDX `dxgi.dll` budget proxy** — overrides the DXGI video memory budget seen by the game, so the layer keeps allocating instead of rejecting requests and trimming textures mid-game when memory gets tight.
- **Automatic release builds** — every `v*` tag builds `vodka.exe`, `vodka-launcher.exe`, `vodka-win64.zip`, `VODKA-Setup.exe` and `SHA256SUMS.txt` with GitHub Actions (`scripts/build-release.ps1`).

## AegisDX in 30 seconds

1. Install with the launcher's **Install AegisDX** button, or copy `aegisdx/dxgi.dll` and `aegisdx/aegisdx.ini` from the release zip next to `vodka.exe` (keep them out of `System32`).
2. Set the budget in **Settings → Advanced → AegisDX Video Budget Broker** (e.g. `Absolute`, `5.5 GB`).
3. Play. The F9 overlay must show the forced `budget_mb` (≈`5632` for 5.5 GB on a 6 GB card whose real budget is `5152`), and `aegisdx.log` must report the hook.

### How it works (in short)

Windows decides how much video memory a game may use — the "DXGI budget". AegisDX only changes the number the game *reads*; nothing else. With `Absolute` at 5.5 GB on a 6 GB card, the game simply behaves as if 5.5 GB were available.

The extra room is not real VRAM. When the game goes past the real budget, Windows quietly moves the excess data to system RAM (visible as "Shared memory" in the F9 overlay). This is what stops allocations from being rejected and textures from being trimmed mid-game. The trade-off is that system RAM is slower than VRAM, so you may notice small hitches ("micro-stutter") while the extra room is in use.

### Limits — what to watch

| | Value | Meaning |
|---|---|---|
| Comfortable everyday overshoot | 300–400 MB | Smooth in most scenes |
| Hard cap (`cap_mb`) | 768 MB | AegisDX never goes past this, whatever you configure |
| Signs you went too far | micro-stutter, in rare cases a driver reset | Lower `budget_gb` (e.g. `5.3`), or use `Boost` with +256 MB |

The real budget is fixed by Windows (≈5152 MB on an RTX 4050 Laptop 6 GB) and AegisDX cannot raise it — it only changes what the game is told.

Want to go back? Delete `dxgi.dll` and `aegisdx.ini` from the game folder, or press **Remove AegisDX** in the launcher.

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
- A small safety note: comments in GitHub issues promising a one-click fix through `iex (irm ...)` commands are scam posts — best ignored.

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

This is meant for personal single-player use on your own machine — please keep it away from multiplayer or anti-cheat protected games.
