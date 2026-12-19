// Analyseur d'expressions -> arbre syntaxique.
export type Node =
  | { t: 'num'; s: string }
  | { t: 'sym'; name: string }
  | { t: 'neg'; a: Node }
  | { t: 'bin'; op: '+' | '-' | '*' | '/' | '^'; a: Node; b: Node; imp?: boolean }
  | { t: 'call'; name: string; args: Node[] }
  | { t: 'post'; op: '!'; a: Node }
  | { t: 'paren'; a: Node }
  | { t: 'list'; items: Node[] }
  | { t: 'mat'; rows: Node[][] }
  | { t: 'sto'; a: Node; name: string }
  | { t: 'rel'; op: string; a: Node; b: Node }
  // nœuds d'affichage uniquement
  | { t: 'text'; s: string }

export class SyntaxErr extends Error { constructor(m = 'Erreur de syntaxe') { super(m) } }

type Tok = { k: 'num' | 'id' | 'op'; v: string }

export const FUNCTIONS = new Set([
  'abs', 'sqrt', '√', 'root', 'exp', 'ln', 'log', 'sin', 'cos', 'tan', 'asin', 'acos', 'atan',
  'arcsin', 'arccos', 'arctan', 'sinh', 'cosh', 'tanh', 'asinh', 'acosh', 'atanh', 'arcsinh', 'arccosh', 'arctanh',
  'floor', 'ceil', 'round', 'frac', 'sign', 're', 'im', 'arg', 'conj', 'binomial', 'permute', 'gcd', 'lcm',
  'rem', 'quo', 'factor', 'random', 'randint', 'min', 'max', 'sum', 'product', 'mean', 'median', 'var', 'stddev',
  'samplestddev', 'sort', 'dim', 'diff', 'int', 'normcdf', 'normcdfrange', 'normpdf', 'invnorm', 'binompdf', 'binomcdf',
  'invbinom', 'poissonpdf', 'poissoncdf', 'geompdf', 'geomcdf', 'det', 'inverse', 'transpose', 'trace', 'identity',
  'ref', 'rref', 'cot', 'sec', 'csc', 'gamma', 'erf', 'deg', 'rad', 'cross', 'dot', 'norm',
])
export const CONSTANTS = new Set(['π', 'pi', 'e', 'i', 'ans', 'inf', '∞'])

export interface ParseOpts {
  isFunc?: (name: string) => boolean // fonctions utilisateur (f, g, u…)
  isVar?: (name: string) => boolean // variables à plusieurs lettres stockées
}

function tokenize(src: string): Tok[] {
  const out: Tok[] = []
  let i = 0
  while (i < src.length) {
    const c = src[i]
    if (c === ' ' || c === '\t') { i++; continue }
    if (/[0-9.]/.test(c)) {
      let j = i
      while (j < src.length && /[0-9]/.test(src[j])) j++
      if (src[j] === '.') { j++; while (j < src.length && /[0-9]/.test(src[j])) j++ }
      if (src[j] === 'ᴇ') {
        let k = j + 1
        if (src[k] === '-' || src[k] === '+' || src[k] === '−') k++
        if (/[0-9]/.test(src[k] ?? '')) { j = k; while (j < src.length && /[0-9]/.test(src[j])) j++ }
      }
      const v = src.slice(i, j).replace('−', '-')
      if (v === '.' ) throw new SyntaxErr()
      out.push({ k: 'num', v }); i = j; continue
    }
    if (c === 'ᴇ') { // "ᴇ5" seul = 1ᴇ5
      let j = i + 1
      if (src[j] === '-' || src[j] === '+' || src[j] === '−') j++
      while (j < src.length && /[0-9]/.test(src[j])) j++
      out.push({ k: 'num', v: '1' + src.slice(i, j).replace('−', '-') }); i = j; continue
    }
    if (/[A-Za-z_θ]/.test(c)) {
      let j = i + 1
      while (j < src.length && /[A-Za-z0-9_]/.test(src[j])) j++
      out.push({ k: 'id', v: src.slice(i, j) }); i = j; continue
    }
    if (c === 'π' || c === '√' || c === '∞') { out.push({ k: 'id', v: c }); i++; continue }
    if (c === '*' && src[i + 1] === '*') { out.push({ k: 'op', v: '^' }); i += 2; continue }
    if (c === '<' && src[i + 1] === '=') { out.push({ k: 'op', v: '≤' }); i += 2; continue }
    if (c === '>' && src[i + 1] === '=') { out.push({ k: 'op', v: '≥' }); i += 2; continue }
    if (c === '-' && src[i + 1] === '>') { out.push({ k: 'op', v: '→' }); i += 2; continue }
    if ('+-−×*÷/^!(),;→=<>≤≥≠[]{}²³|'.includes(c)) {
      const map: Record<string, string> = { '−': '-', '×': '*', '÷': '/' }
      out.push({ k: 'op', v: map[c] ?? c }); i++; continue
    }
    throw new SyntaxErr()
  }
  return out
}

export function parse(src: string, opts: ParseOpts = {}): Node {
  const toks = tokenize(src)
  if (!toks.length) throw new SyntaxErr()
  let p = 0
  const peek = () => toks[p]
  const isOp = (v: string) => toks[p]?.k === 'op' && toks[p].v === v
  const eat = (v: string) => { if (!isOp(v)) throw new SyntaxErr(); p++ }
  const isFn = (n: string) => FUNCTIONS.has(n) || !!opts.isFunc?.(n)

  function parseTop(): Node {
    const a = parseRel()
    if (isOp('→')) {
      p++
      const t = peek()
      if (!t || t.k !== 'id') throw new SyntaxErr()
      p++
      return { t: 'sto', a, name: t.v }
    }
    return a
  }
  function parseRel(): Node {
    const a = parseAdd()
    const t = peek()
    if (t && t.k === 'op' && ['=', '<', '>', '≤', '≥', '≠'].includes(t.v)) {
      p++
      return { t: 'rel', op: t.v, a, b: parseAdd() }
    }
    return a
  }
  function parseAdd(): Node {
    let a = parseMul()
    while (isOp('+') || isOp('-')) {
      const op = peek().v as '+' | '-'; p++
      a = { t: 'bin', op, a, b: parseMul() }
    }
    return a
  }
  function startsPrimary(t: Tok | undefined) {
    if (!t) return false
    if (t.k === 'num' || t.k === 'id') return true
    return t.k === 'op' && (t.v === '(' || t.v === '{' || t.v === '[' || t.v === '|')
  }
  function parseMul(): Node {
    let a = parseUnary()
    for (;;) {
      if (isOp('*') || isOp('/')) {
        const op = peek().v as '*' | '/'; p++
        a = { t: 'bin', op, a, b: parseUnary() }
      } else if (startsPrimary(peek()) && !(isOp('|') && absDepth > 0)) {
        a = { t: 'bin', op: '*', a, b: parsePow(), imp: true }
      } else break
    }
    return a
  }
  function parseUnary(): Node {
    if (isOp('-')) { p++; return { t: 'neg', a: parseUnary() } }
    if (isOp('+')) { p++; return parseUnary() }
    return parsePow()
  }
  function parsePow(): Node {
    const base = parsePost()
    if (isOp('^')) { p++; return { t: 'bin', op: '^', a: base, b: parseUnary() } }
    return base
  }
  function parsePost(): Node {
    let a = parsePrimary()
    for (;;) {
      if (isOp('!')) { p++; a = { t: 'post', op: '!', a } }
      else if (isOp('²')) { p++; a = { t: 'bin', op: '^', a, b: { t: 'num', s: '2' } } }
      else if (isOp('³')) { p++; a = { t: 'bin', op: '^', a, b: { t: 'num', s: '3' } } }
      else break
    }
    return a
  }
  let absDepth = 0
  function parseArgs(): Node[] {
    eat('(')
    const args: Node[] = []
    if (isOp(')')) { p++; return args }
    for (;;) {
      args.push(parseTop())
      if (isOp(',') || isOp(';')) { p++; continue }
      eat(')')
      return args
    }
  }
  function parsePrimary(): Node {
    const t = peek()
    if (!t) throw new SyntaxErr()
    if (t.k === 'num') { p++; return { t: 'num', s: t.v } }
    if (t.k === 'op') {
      if (t.v === '(') { p++; const a = parseTop(); eat(')'); return { t: 'paren', a } }
      if (t.v === '|') { p++; absDepth++; const a = parseAdd(); absDepth--; eat('|'); return { t: 'call', name: 'abs', args: [a] } }
      if (t.v === '{') {
        p++
        const items: Node[] = []
        if (!isOp('}')) for (;;) { items.push(parseAdd()); if (isOp(',') || isOp(';')) { p++; continue } break }
        eat('}')
        return { t: 'list', items }
      }
      if (t.v === '[') {
        p++
        const rows: Node[][] = []
        if (isOp('[')) {
          while (isOp('[')) {
            p++
            const row: Node[] = []
            for (;;) { row.push(parseAdd()); if (isOp(',') || isOp(';')) { p++; continue } break }
            eat(']')
            rows.push(row)
            if (isOp(',') || isOp(';')) p++
          }
        } else {
          const row: Node[] = []
          for (;;) { row.push(parseAdd()); if (isOp(',') || isOp(';')) { p++; continue } break }
          rows.push(row)
        }
        eat(']')
        if (rows.some((r) => r.length !== rows[0].length)) throw new SyntaxErr()
        return { t: 'mat', rows }
      }
      throw new SyntaxErr()
    }
    // identifiant
    p++
    let name = t.v
    if (name === 'pi') name = 'π'
    if (name === '√') {
      if (isOp('(')) { const args = parseArgs(); if (args.length !== 1) throw new SyntaxErr(); return { t: 'call', name: 'sqrt', args } }
      return { t: 'call', name: 'sqrt', args: [parsePost()] }
    }
    const aliases: Record<string, string> = { arcsin: 'asin', arccos: 'acos', arctan: 'atan', arcsinh: 'asinh', arccosh: 'acosh', arctanh: 'atanh' }
    if (isFn(name) && isOp('(')) return { t: 'call', name: aliases[name] ?? name, args: parseArgs() }
    if (isFn(name) && !opts.isFunc?.(name) && FUNCTIONS.has(name) && name !== 'e') {
      // sin x  (sans parenthèse) : argument = facteur suivant
      if (startsPrimary(peek())) return { t: 'call', name: aliases[name] ?? name, args: [parsePow()] }
      throw new SyntaxErr()
    }
    if (CONSTANTS.has(name) || name.length === 1 || opts.isVar?.(name)) return { t: 'sym', name }
    // nom inconnu à plusieurs lettres : produit de variables (xy = x×y)
    let node: Node | null = null
    let i = 0
    while (i < name.length) {
      // repère un nom connu en préfixe (ex. "xsin" n'arrive pas ici, mais "ans" oui)
      let piece = name[i]
      for (const known of ['ans', 'pi']) if (name.startsWith(known, i)) { piece = known; break }
      if (/[0-9]/.test(piece)) {
        let j = i; while (j < name.length && /[0-9]/.test(name[j])) j++
        piece = name.slice(i, j)
        const nn: Node = { t: 'num', s: piece }
        node = node ? { t: 'bin', op: '*', a: node, b: nn, imp: true } : nn
        i = j; continue
      }
      const s: Node = { t: 'sym', name: piece === 'pi' ? 'π' : piece }
      node = node ? { t: 'bin', op: '*', a: node, b: s, imp: true } : s
      i += piece.length
    }
    return node!
  }

  const res = parseTop()
  if (p < toks.length) throw new SyntaxErr()
  return res
}

// Variables libres (lettres) utilisées dans une expression
export function freeSymbols(n: Node, acc = new Set<string>()): Set<string> {
  switch (n.t) {
    case 'sym': if (!CONSTANTS.has(n.name)) acc.add(n.name); break
    case 'neg': case 'paren': case 'post': freeSymbols(n.a, acc); break
    case 'bin': case 'rel': freeSymbols(n.a, acc); freeSymbols(n.b, acc); break
    case 'call': n.args.forEach((a) => freeSymbols(a, acc)); break
    case 'list': n.items.forEach((a) => freeSymbols(a, acc)); break
    case 'mat': n.rows.forEach((r) => r.forEach((a) => freeSymbols(a, acc))); break
    case 'sto': freeSymbols(n.a, acc); break
  }
  return acc
}

export function usesImaginary(n: Node): boolean {
  switch (n.t) {
    case 'sym': return n.name === 'i'
    case 'neg': case 'paren': case 'post': case 'sto': return usesImaginary(n.a)
    case 'bin': case 'rel': return usesImaginary(n.a) || usesImaginary(n.b)
    case 'call': return n.name === 're' || n.name === 'im' || n.name === 'arg' || n.name === 'conj' || n.args.some(usesImaginary)
    case 'list': return n.items.some(usesImaginary)
    case 'mat': return n.rows.some((r) => r.some(usesImaginary))
  }
  return false
}
