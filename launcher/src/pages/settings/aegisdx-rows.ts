import { invoke } from '@tauri-apps/api/core'
import type { AegisdxFitOverride } from '../../budget'
import { flashSaved, setNotice } from '../../feedback'
import { t } from '../../i18n'
import { el, tx } from '../../render'
import { state } from '../../state'
import { views } from '../../views'

/** Mirrors launcher/src-tauri/src/aegisdx.rs (serde camelCase). */
export interface AegisDxState {
  dll: boolean
  ini: boolean
  mode: string
  capMb: number
  log: boolean
}

let current: AegisDxState | undefined
let loading: Promise<void> | undefined

function larpExe(): string {
  return state.config.paths.larpExe
}

function refreshFitUi(): void {
  views.updateQuickGraphics()
  if (state.tab === 'Settings') views.refreshSettingsViewPreservingFocus()
}

/** Effective AegisDX override for the VRAM fit meter; undefined when inactive. */
export function aegisdxFitOverride(): AegisdxFitOverride | undefined {
  if (!current && !loading && !state.config.linux) void ensureLoaded()
  const next = current
  if (!next || state.config.linux || !next.ini || next.mode === 'off') return undefined
  return { auto: true }
}

function ensureLoaded(): Promise<void> {
  loading ??= invoke<AegisDxState>('aegisdx_load', { larpExe: larpExe() })
    .then(next => { current = next; refreshFitUi() })
    .catch(error => {
      current = { dll: false, ini: false, mode: 'auto', capMb: 768, log: true }
      setNotice(error, true)
    })
    .finally(() => { loading = undefined })
  return loading
}

function refresh(): void {
  const group = el('aegisdx-group')
  if (group) group.innerHTML = inner()
}

function inner(): string {
  const next = current
  const status = next ? tx(next.dll ? 'dxgi.dll installed' : 'dxgi.dll missing') : '…'
  return `
    <div class="flat-rows">
      <div class="setting-row" data-row-key="aegisdx-log">
        <div class="setting-info">
          <div class="setting-label-row">
            <label class="setting-label" for="aegisdx-log">${tx('Write aegisdx.log')}</label>
          </div>
          <p class="setting-desc"><strong>${status}</strong> · ${tx('The video memory budget adapts automatically to what is really in use (NVIDIA driver, DWM, other apps): the game sees about 9% more than the real budget, up to a hard extra limit of 768 MB.')}</p>
        </div>
        <div class="setting-control-cell">
          <span class="switch">
            <input type="checkbox" role="switch" id="aegisdx-log" data-aegisdx-field="log"
              aria-label="${tx('Write aegisdx.log')}"${next?.log ?? true ? ' checked' : ''}${next ? '' : ' disabled'}>
            <span class="switch-track" aria-hidden="true"></span>
          </span>
        </div>
      </div>
    </div>`
}

export function renderAegisDxRows(): string {
  void ensureLoaded().then(refresh)
  return `<div id="aegisdx-group">${inner()}</div>`
}

export async function setAegisDxField(input: HTMLInputElement): Promise<void> {
  await ensureLoaded()
  if (!current || input.dataset.aegisdxField !== 'log') return
  try {
    current = await invoke<AegisDxState>('aegisdx_save', {
      larpExe: larpExe(),
      values: { ...current, log: input.checked },
    })
    flashSaved(t('Saved'))
    refreshFitUi()
  } catch (error) {
    setNotice(error, true)
    input.checked = !input.checked
  }
}
