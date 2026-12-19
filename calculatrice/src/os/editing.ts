// Édition de texte sur une ligne (ou plusieurs) avec curseur.
import type { Resolved } from './keys'

export interface EditState { text: string; cursor: number }
export const edit = (text = ''): EditState => ({ text, cursor: text.length })

const FN_BEFORE = /(asin|acos|atan|sinh|cosh|tanh|asinh|acosh|atanh|sin|cos|tan|ln|log|log10|exp|sqrt|abs|root|diff|int|sum|product|binomial|permute|normcdf|normcdfrange|invnorm|normpdf|binompdf|binomcdf|poissonpdf|poissoncdf|geompdf|geomcdf|invbinom|floor|ceil|round|frac|gcd|lcm|rem|quo|factor|randint|random|min|max|mean|median|var|stddev|samplestddev|sort|dim|det|inverse|transpose|trace|identity|ref|rref|re|im|arg|conj|sign|√|e\^)\($/

export function insert(s: EditState, raw: string): EditState {
  const marker = raw.indexOf('§')
  let ins = raw.replace('§', '')
  // saut au-dessus d'une parenthèse fermante déjà présente
  if (ins === ')' && s.text[s.cursor] === ')') return { text: s.text, cursor: s.cursor + 1 }
  if (ins === '|' && s.text[s.cursor] === '|') return { text: s.text, cursor: s.cursor + 1 }
  const text = s.text.slice(0, s.cursor) + ins + s.text.slice(s.cursor)
  const cursor = s.cursor + (marker >= 0 ? marker : ins.length)
  return { text, cursor }
}

export function backspace(s: EditState): EditState {
  if (s.cursor === 0) return s
  const before = s.text.slice(0, s.cursor)
  // supprime un appel de fonction vide entier : « sin() »
  const m = FN_BEFORE.exec(before)
  if (m) {
    const start = s.cursor - m[0].length
    const after = s.text.slice(s.cursor)
    const rest = after.startsWith(')') ? after.slice(1) : after
    return { text: s.text.slice(0, start) + rest, cursor: start }
  }
  if (before.endsWith('(') && s.text[s.cursor] === ')') {
    return { text: s.text.slice(0, s.cursor - 1) + s.text.slice(s.cursor + 1), cursor: s.cursor - 1 }
  }
  if (before.endsWith('ans')) return { text: s.text.slice(0, s.cursor - 3) + s.text.slice(s.cursor), cursor: s.cursor - 3 }
  return { text: s.text.slice(0, s.cursor - 1) + s.text.slice(s.cursor), cursor: s.cursor - 1 }
}

// Applique une action d'édition ; renvoie null si l'action ne concerne pas l'édition.
export function applyEdit(s: EditState, r: Resolved, multiline = false): EditState | null {
  switch (r.action) {
    case 'text': return r.text != null ? insert(s, r.text) : s
    case 'backspace': return backspace(s)
    case 'clear': return { text: '', cursor: 0 }
    case 'left': return s.cursor > 0 ? { ...s, cursor: s.cursor - 1 } : null
    case 'right': return s.cursor < s.text.length ? { ...s, cursor: s.cursor + 1 } : null
    case 'lineStart': {
      if (!multiline) return { ...s, cursor: 0 }
      const i = s.text.lastIndexOf('\n', s.cursor - 1)
      return { ...s, cursor: i + 1 }
    }
    case 'lineEnd': {
      if (!multiline) return { ...s, cursor: s.text.length }
      const i = s.text.indexOf('\n', s.cursor)
      return { ...s, cursor: i < 0 ? s.text.length : i }
    }
    case 'up': case 'down': {
      if (!multiline) return null
      const lines = s.text.split('\n')
      let pos = 0, li = 0
      for (; li < lines.length; li++) { if (s.cursor <= pos + lines[li].length) break; pos += lines[li].length + 1 }
      const col = s.cursor - pos
      const target = r.action === 'up' ? li - 1 : li + 1
      if (target < 0 || target >= lines.length) return null
      let p = 0
      for (let i = 0; i < target; i++) p += lines[i].length + 1
      return { ...s, cursor: p + Math.min(col, lines[target].length) }
    }
  }
  return null
}

// Presse-papiers interne
let clipboard = ''
export function setClipboard(t: string) { clipboard = t; try { navigator.clipboard?.writeText(t).catch(() => {}) } catch { /* */ } }
export function getClipboard() { return clipboard }
