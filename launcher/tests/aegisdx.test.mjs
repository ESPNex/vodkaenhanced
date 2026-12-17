import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import test from 'node:test'

const LANGS = ['ar', 'de', 'es', 'fr', 'it', 'ja', 'ko', 'pl', 'pt-BR', 'ru', 'tr', 'zh-CN', 'zh-TW']

const STRINGS = [
  'AegisDX Video Budget Broker',
  'AegisDX status',
  'dxgi.dll installed',
  'dxgi.dll missing',
  'Forces the DXGI video memory budget shown to the game. Budget above the real value overflows into shared system memory with possible micro-stutter.',
  'Mode',
  'Absolute',
  'Boost',
  'Off (pass-through)',
  'Forced budget (GB)',
  'Forces this exact budget in Absolute mode.',
  'Budget boost (MB)',
  'Added on top of the real budget in Boost mode.',
  'Safety cap (MB)',
  'Maximum overshoot above the real budget. Above 768 MB the stutter and TDR risk grows sharply.',
  'Write aegisdx.log',
  'Install AegisDX',
  'Remove AegisDX',
  'AegisDX installed.',
  'AegisDX removed.',
  'Not bundled with this build. Copy dxgi.dll and aegisdx.ini from the release zip next to vodka.exe.',
  'AegisDX budget',
]

// Loanwords and identical cognates that legitimately match the English key.
const SAME_AS_ENGLISH = new Set(['Boost', 'Mode'])

function catalog(lang) {
  const source = readFileSync(new URL('../src/locales/' + lang + '.ts', import.meta.url), 'utf8')
  const start = source.indexOf('export default {')
  const end = source.lastIndexOf('} satisfies')
  assert.ok(start >= 0 && end > start, lang + ': catalog shape')
  const body = source.slice(start + 'export default '.length, end + 1)
  return new Function('return (' + body + ')')()
}

test('AegisDX launcher strings exist in every supported locale', () => {
  for (const lang of LANGS) {
    const messages = catalog(lang)
    for (const key of STRINGS) {
      assert.equal(typeof messages[key], 'string', lang + ' missing ' + JSON.stringify(key))
      assert.ok(messages[key].trim(), lang + ' empty ' + JSON.stringify(key))
    }
  }
})

test('AegisDX launcher strings are translated, not copied from English', () => {
  for (const lang of LANGS) {
    const messages = catalog(lang)
    for (const key of STRINGS) {
      if (SAME_AS_ENGLISH.has(key)) continue
      assert.notEqual(messages[key], key, lang + ' untranslated ' + JSON.stringify(key))
    }
  }
})

test('AegisDX rows wire every UI string through translation', () => {
  const rows = readFileSync(new URL('../src/pages/settings/aegisdx-rows.ts', import.meta.url), 'utf8')
  const rowsTs = readFileSync(new URL('../src/pages/settings/rows.ts', import.meta.url), 'utf8')
  const fit = readFileSync(new URL('../src/vram-fit.ts', import.meta.url), 'utf8')
  for (const key of STRINGS) {
    const needle = "'" + key + "'"
    assert.ok(rows.includes(needle) || rowsTs.includes(needle) || fit.includes(needle), 'UI never uses ' + JSON.stringify(key))
  }
})
