# AegisDX — Video Budget Broker

A `dxgi.dll` proxy that adjusts the DXGI video memory budget seen by the
game. It intercepts `QueryVideoMemoryInfo` (the API the layer uses to read the
budget) and reports a slightly larger, automatically adapting number.

## How it works

Windows fixes the real budget (≈5152 MB on an RTX 4050 Laptop 6 GB) and moves
it up and down with what the NVIDIA driver, DWM and other apps actually use.
AegisDX reports about **3/32 (~9%) more** than that live value, with a hard
extra limit of `cap_mb` (768 MB by default). Because the base is the live real
budget, what the game sees **adapts automatically** to real usage — there is
nothing to configure.

The extra room comes in two parts. The GPU physically holds more VRAM than
the budget line (5920 MB against a ≈5152 MB budget on a 6 GB card), and
roughly 350-400 MB of that gap is typically still free. When the game goes
past the real budget, that free VRAM takes the first few hundred megabytes —
real, fast memory. Only what does not fit there spills into shared system RAM
(the "spill" visible as Shared memory on the F9 overlay) instead of being
rejected or trimmed mid-game. The spill keeps the game allocating smoothly —
but system RAM is slower than VRAM, so the part living there can show up as
micro-stutter. The budget is not a fixed number: it moves with what the
driver, DWM and other apps use, and 5920 MB is the hardware limit no setting
can pass.

## Limits and what to expect

- The automatic headroom is ≈9% of the real budget — on a 6 GB card that is
  about +480 MB on top of a 5152 MB budget.
- `cap_mb=768` is the hard limit: whatever happens, the proxy never adds more
  than that.
- Moving data to system RAM usually works without crashes. Under very heavy
  pressure a driver reset is still possible — AegisDX lowers that risk, it
  cannot remove it entirely.
- If you notice heavy stutter, lower `cap_mb` (e.g. 384) or set `mode=off`.
- Companion settings that pair well: Series S, DLSS Performance, textures one
  or two levels down, Trim to fit.

## Install / remove

AegisDX is **installed together with VODKA** — both `VODKA-Setup.exe` and
`vodka-win64.zip` place `dxgi.dll` and `aegisdx.ini` next to `vodka.exe`.

- Verify: the F9 overlay shows the adjusted `budget_mb` (≈5632 on a 6 GB card)
  and `aegisdx.log` contains `hook active: QueryVideoMemoryInfo slot 14
  (real budget ... MB)`.
- Rollback: set `mode=off` in `aegisdx.ini`, or delete `dxgi.dll` and
  `aegisdx.ini` from the VODKA folder.

## Configuration (`aegisdx.ini`, advanced)

The shipped file needs no editing:

```ini
[budget]
; auto (default) = automatic budget | off = pass-through
mode=auto

; Hard limit on the automatic headroom (MB).
cap_mb=768

; Log to aegisdx.log (1=on, 0=off)
log=1
```

Environment variables override the INI for debugging: `AEGISDX_MODE`
(`auto`|`off`), `AEGISDX_CAP_MB`. The VODKA launcher shows the same panel under
**Settings → Advanced → AegisDX Video Budget Broker** (all 13 launcher
locales), with a switch for `aegisdx.log`.

## Coexistence with other `dxgi.dll` proxies (e.g. Menyoo DX12)

Only one `dxgi.dll` can be primary in a folder. Options:

- **A (recommended): the `dxgi_chain` method** — keep the other tool's
  `dxgi.dll` as primary and rename AegisDX's file to `dxgi_chain.dll`. The
  primary proxy chains it at startup (ReShade-style) and AegisDX adjusts the
  budget on top.
- **B:** install the other tool as `version.dll` (Menyoo's installer offers
  this when it detects a third-party `dxgi.dll`) and keep AegisDX as
  `dxgi.dll`.
- **C:** load the other tool as `mods\` plugin (less reliable on larp-derived
  builds).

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
