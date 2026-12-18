import type { AegisdxFitOverride } from '../../budget'
import { state } from '../../state'

/**
 * Effective AegisDX override for the VRAM fit meter; undefined when inactive.
 * The budget adjustment is built into the runtime (v0.7.9+) and is driven by
 * the AegisDX launch option; the meter counts its headroom when the option is
 * on. Mirrors launcher/src-tauri/src/config.rs (`aegisdx`).
 */
export function aegisdxFitOverride(): AegisdxFitOverride | undefined {
  if (state.config.linux || !state.config.launch.aegisdx) return undefined
  return { auto: true }
}
