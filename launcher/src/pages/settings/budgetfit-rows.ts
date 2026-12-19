import type { FitOverride } from '../../budget'
import { state } from '../../state'

/**
 * Effective budget-fit override for the VRAM fit meter; undefined when inactive.
 * The budget adjustment is built into the runtime (v0.7.9+) and is driven by
 * the automatic budget adjustment launch option; the meter counts its headroom when it is
 * on. Mirrors launcher/src-tauri/src/config.rs (`budget_fit`).
 */
export function fitOverride(): FitOverride | undefined {
  if (state.config.linux || !state.config.launch.budgetFit) return undefined
  return { auto: true }
}
