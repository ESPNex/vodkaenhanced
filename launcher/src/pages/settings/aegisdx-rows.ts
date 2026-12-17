import { invoke } from '@tauri-apps/api/core'
import { flashSaved, setNotice } from '../../feedback'
import { t } from '../../i18n'
import { el, tx } from '../../render'
import { state } from '../../state'
import { views } from '../../views'
import type { AegisdxFitOverride } from '../../budget'

/** Mirrors launcher/src-tauri/src/aegisdx.rs (serde camelCase). */
export interface AegisDxState {
  dll: boolean
  ini: boolean
  bundled: boolean
  mode: string
  budgetGb: number
  budgetMb: number
  boostMb: number
  capMb: number
  log: boolean
}

export const AEGISDX_MODES = ['absolute', 'boost', 'off'] as const

const modeLabels: Record<string, string> = {
  absolute: 'Absolute',
  boost: 'Boost',
  off: 'Off (pass-through)',
}

let current: AegisDxState | undefined
let loading: Promise<void> | undefined

function larpExe(): string {
  return state.config.paths.larpExe
}

function fallback(): AegisDxState {
  return { dll: false, ini: false, bundled: false, mode: 'absolute', budgetGb: 5.5, budgetMb: 0, boostMb: 256, capMb: 768, log: true }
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
  if (next.mode === 'absolute') return { absoluteGb: next.budgetMb > 0 ? next.budgetMb / 1024 : next.budgetGb }
  if (next.mode === 'boost') return { boostMb: next.boostMb }
  return undefined
}

function ensureLoaded(): Promise<void> {
  loading ??= invoke<AegisDxState>('aegisdx_load', { larpExe: larpExe() })
    .then(next => { current = next; refreshFitUi() })
    .catch(error => {
      current = fallback()
      setNotice(error, true)
    })
    .finally(() => { loading = undefined })
  return loading
}

function refresh(): void {
  const group = el('aegisdx-group')
  if (group) group.innerHTML = inner()
}

function aegisdxStatusText(next: AegisDxState): string {
  return tx(next.dll ? 'dxgi.dll installed' : 'dxgi.dll missing')
}

function inner(): string {
  const next = current
  const disabled = next ? '' : ' disabled'
  const busy = loading ? ' disabled' : ''
  const mode = next?.mode ?? 'absolute'
  const numberRow = (key: string, label: string, desc: string, value: number, min: number, max: number, step: string) => `
    <div class="setting-row" data-row-key="aegisdx-${key}">
      <div class="setting-info">
        <div class="setting-label-row">
          <label class="setting-label" for="aegisdx-${key}">${tx(label)}</label>
        </div>
        <p class="setting-desc">${tx(desc)}</p>
      </div>
      <div class="setting-control-cell">
        <input type="number" class="input" id="aegisdx-${key}" data-aegisdx-field="${key}"
          min="${min}" max="${max}" step="${step}" value="${value}"${disabled}${busy}>
      </div>
    </div>`
  return `
    <div class="flat-rows">
      <div class="setting-row" data-row-key="aegisdx-status">
        <div class="setting-info">
          <div class="setting-label-row">
            <span class="setting-label">${tx('AegisDX status')}</span>
          </div>
          <p class="setting-desc"><strong>${next ? aegisdxStatusText(next) : '…'}</strong> · ${tx('Forces the DXGI video memory budget shown to the game. Budget above the real value overflows into shared system memory with possible micro-stutter.')}${next && !next.bundled && !next.dll ? ' ' + tx('Not bundled with this build. Copy dxgi.dll and aegisdx.ini from the release zip next to vodka.exe.') : ''}</p>
        </div>
        <div class="setting-control-cell" role="group" aria-label="${tx('AegisDX status')}">
          <button type="button" class="btn sm" data-aegisdx-action="install"${disabled}${busy}${next && !next.bundled ? ' disabled' : ''}>${tx('Install AegisDX')}</button>
          <button type="button" class="btn sm ghost" data-aegisdx-action="remove"${disabled}${busy}>${tx('Remove AegisDX')}</button>
        </div>
      </div>
      <div class="setting-row" data-row-key="aegisdx-mode">
        <div class="setting-info">
          <div class="setting-label-row">
            <span class="setting-label">${tx('Mode')}</span>
          </div>
        </div>
        <div class="setting-control-cell wide">
          <div class="segmented" role="radiogroup" aria-label="${tx('Mode')}">
            ${AEGISDX_MODES.map((value, index) => `<button type="button" class="seg-btn" role="radio" id="aegisdx-mode-${index}"
              data-aegisdx-action="mode" data-aegisdx-value="${value}" aria-checked="${value === mode}"
              tabindex="${value === mode ? 0 : -1}"${disabled}${busy}>${tx(modeLabels[value])}</button>`).join('')}
          </div>
        </div>
      </div>
      ${numberRow('budgetGb', 'Forced budget (GB)', 'Forces this exact budget in Absolute mode.', next?.budgetGb ?? 5.5, 1, 32, '0.1')}
      ${numberRow('boostMb', 'Budget boost (MB)', 'Added on top of the real budget in Boost mode.', next?.boostMb ?? 256, 32, 4096, '32')}
      ${numberRow('capMb', 'Safety cap (MB)', 'Maximum overshoot above the real budget. Above 768 MB the stutter and TDR risk grows sharply.', next?.capMb ?? 768, 0, 4096, '64')}
      <div class="setting-row" data-row-key="aegisdx-log">
        <div class="setting-info">
          <div class="setting-label-row">
            <span class="setting-label">${tx('Write aegisdx.log')}</span>
          </div>
        </div>
        <div class="setting-control-cell">
          <span class="switch">
            <input type="checkbox" role="switch" id="aegisdx-log" data-aegisdx-field="log"
              aria-label="${tx('Write aegisdx.log')}"${next?.log ?? true ? ' checked' : ''}${disabled}${busy}>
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

export async function runAegisDxAction(action: string, button: HTMLButtonElement): Promise<void> {
  await ensureLoaded()
  if (!current) return
  button.disabled = true
  try {
    if (action === 'mode') {
      const value = button.dataset.aegisdxValue
      if (!value || value === current.mode) return
      current = await invoke<AegisDxState>('aegisdx_save', {
        larpExe: larpExe(),
        values: { ...current, mode: value },
      })
      refresh()
      refreshFitUi()
      flashSaved(t('Saved'))
    } else if (action === 'install') {
      current = await invoke<AegisDxState>('aegisdx_install', { larpExe: larpExe() })
      refresh()
      refreshFitUi()
      flashSaved(t('AegisDX installed.'))
    } else if (action === 'remove') {
      current = await invoke<AegisDxState>('aegisdx_remove', { larpExe: larpExe() })
      refresh()
      refreshFitUi()
      flashSaved(t('AegisDX removed.'))
    }
  } catch (error) {
    setNotice(error, true)
  } finally {
    button.disabled = false
  }
}

export async function setAegisDxField(input: HTMLInputElement): Promise<void> {
  await ensureLoaded()
  if (!current) return
  const key = input.dataset.aegisdxField
  if (!key) return
  const next = { ...current }
  if (key === 'log') {
    next.log = input.checked
  } else if (key === 'budgetGb') {
    const value = Number(input.value)
    if (!(value >= 1 && value <= 32)) {
      input.value = String(current.budgetGb)
      return
    }
    next.budgetGb = Math.round(value * 10) / 10
  } else if (key === 'boostMb') {
    const value = Math.round(Number(input.value))
    if (!(value >= 32 && value <= 4096)) {
      input.value = String(current.boostMb)
      return
    }
    next.boostMb = value
  } else if (key === 'capMb') {
    const value = Math.round(Number(input.value))
    if (!(value >= 0 && value <= 4096)) {
      input.value = String(current.capMb)
      return
    }
    next.capMb = value
  } else {
    return
  }
  try {
    current = await invoke<AegisDxState>('aegisdx_save', { larpExe: larpExe(), values: next })
    flashSaved(t('Saved'))
    refreshFitUi()
  } catch (error) {
    setNotice(error, true)
    refresh()
  }
}
