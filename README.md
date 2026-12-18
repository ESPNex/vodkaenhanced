# VODKA Enhanced

**VODKA Enhanced** is a community build of **[VODKA](https://github.com/skuza-oss/vodka)** by skuza — a high-performance standalone Windows x64 D3D12 Xbox Series compatibility layer and desktop launcher. It adds the **AegisDX Video Budget Broker** (built into the runtime) and automatic release builds on top of upstream `v0.7.7`, and changes two stability defaults from upstream (the DLSS Super Resolution feature stays resident, and the frame generation unlocker is opt-in) plus two memory defaults (texture growth is not refused for copy slabs, and binned copy slabs are on). Everything else is upstream `v0.7.7`.

**This repository and its release archives contain no original game files, game code, game assets, saves, caches, or proprietary SDK binaries.** Supply your own copy of the Xbox Series title. The project is independent of the game's developer and publisher.

## What's new compared to upstream

- **AegisDX Video Budget Broker** — adjusts the video memory budget the game and the layer read, **built into `vodka.exe`** (v0.7.9+; the old `dxgi.dll` wrapper is retired — delete `dxgi.dll`/`aegisdx.ini` if you have them from an older install). It is **fully automatic**: the budget follows what is really in use (NVIDIA driver, DWM, other apps). Nothing extra to install.
- **Launcher panel** — **Settings → Advanced → AegisDX Video Budget Broker**, translated in all 13 launcher locales, with a single switch for the budget adjustment (on by default).
- **Automatic release builds** — every `v*` tag builds `vodka.exe`, `vodka-launcher.exe`, `vodka-win64.zip`, `VODKA-Setup.exe` and `SHA256SUMS.txt` with GitHub Actions (`scripts/build-release.ps1`).
- **Stability and memory defaults** — the DLSS Super Resolution feature stays resident (v0.6.3 behaviour), the frame generation unlocker is opt-in (#3938), texture growth is not refused because copy slabs grew (v0.7.6 rule), and binned copy slabs are on. Every change has an environment switch to restore the upstream behaviour.

## How AegisDX works (in short)

Windows decides how much video memory a game may use — the "DXGI budget" — and that number already moves up and down with what the NVIDIA driver, DWM and other apps actually take. AegisDX (built into the runtime) changes only the number the game and the layer *read*: it shows about **9% more** than the real budget, with a hard extra limit of **768 MB**. Because the base is the live real budget, the number the game sees **adapts automatically** to what is really in use.

The extra room comes in two stages. First there is the free VRAM that typically sits above the budget line (around 350–400 MB on the tested 6 GB GPU — real and fast). Beyond that, when the game goes past the real budget, Windows quietly moves the excess data to system RAM (visible as "Shared memory" in the F9 overlay). This is what stops allocations from being rejected and textures from being trimmed mid-game. The trade-off is that system RAM is slower than VRAM, so you may notice small hitches ("micro-stutter") while the extra room is in use.

### Limits — what to watch

| | Value | Meaning |
|---|---|---|
| Automatic headroom | ≈ 9% of the real budget | Follows real usage (driver, DWM, other apps) |
| Hard cap (`LARP_AEGISDX_CAP_MB`) | 768 MB | AegisDX never adds more than this, whatever happens |
| Signs you went too far | micro-stutter, in rare cases a driver reset | Turn the launcher switch off (`LARP_AEGISDX_MODE=off`), or lower the cap |

AegisDX cannot raise the hardware limit (5920 MB on an RTX 4050 Laptop 6 GB), and the real budget is not a fixed number — it moves with the driver, DWM and other apps (≈5152 MB on that card in the tested session). AegisDX only changes what the game is told.

Want to go back? Turn the switch off in the launcher, or set `LARP_AEGISDX_MODE=off`.

## In the launcher

**Settings → Advanced → AegisDX Video Budget Broker** has one switch: **AegisDX budget adjustment** (on by default). The *Approx. VRAM fit* meter accounts for the automatic budget and labels it `AegisDX budget`. No other configuration is needed — or possible: the budget is automatic by design.

## Menyoo DX12

Menyoo DX12 is itself a `dxgi.dll` proxy. Since the AegisDX budget adjustment is built into the runtime (v0.7.9+), there is **nothing to chain**: install Menyoo DX12 normally, keep its `dxgi.dll` in the VODKA folder, and start the game from the launcher. Verify with **F7** (Menyoo menu) and **F9** (the `DXGI budget` row shows the adjusted budget).

Notes:

- If you still have AegisDX's old `dxgi.dll` and `aegisdx.ini` from a v0.7.8 install, delete them — they are unused now and would fight Menyoo for the `dxgi.dll` name.
- Diagnose load problems with `menyooStuff\menyoo_proxy.log` (Menyoo) and the launcher's **Open Logs Folder** output (budget: the runtime logs the first adjustments as `AegisDX budget: real=… -> shown=…`).
- A small safety note: comments in GitHub issues promising a one-click fix through `iex (irm ...)` commands are scam posts — best ignored.

## Configuration (advanced)

The launcher switch is enough. Two power-user environment variables (they pass through the launcher):

| Variable | Default | Effect |
|---|---|---|
| `LARP_AEGISDX_MODE=off` | auto | Show the real video memory budget (no adjustment) |
| `LARP_AEGISDX_CAP_MB=<n>` | 768 | Change the hard limit on the automatic headroom (MiB) |

The runtime logs the first adjustments (`AegisDX budget: real=… MB -> shown=… MB`) in the game log.

## Downloads

- https://github.com/ESPNex/vodkaenhanced/releases
- `VODKA-Setup.exe` or `vodka-win64.zip` and `SHA256SUMS.txt`. The budget adjustment is **inside `vodka.exe`** (v0.7.9+) — no extra files. Verify hashes with `Get-FileHash -Algorithm SHA256` before running.

## Building from source

- Launcher tests: `cd launcher && pnpm install && pnpm test` (Node 22+).
- Release packages: `scripts/build-release.ps1` on Windows (also run by CI on every `v*` tag).

Antivirus heuristics sometimes flag proxy DLLs (the same happens to ReShade and SpecialK); the full source is included so you can rebuild the binary yourself.

## Credits

- **[@skuza](https://github.com/skuza-oss)** and the upstream [skuza-oss/vodka](https://github.com/skuza-oss/vodka) community for VODKA.
- AegisDX Video Budget Broker and VODKA Enhanced by **[@ESPNex](https://github.com/ESPNex)**.

This is meant for personal single-player use on your own machine — please keep it away from multiplayer or anti-cheat protected games.
