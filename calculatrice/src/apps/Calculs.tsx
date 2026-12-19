import { useLayoutEffect, useRef, useState } from 'react'
import { useKeys, useOS, type MenuItem } from '../os/os'
import { resolve } from '../os/keys'
import { EditLine } from '../os/ui'
import { applyEdit, edit, insert, setClipboard, getClipboard, type EditState } from '../os/editing'
import { usePersistent, useSettings, fmtOpts, vars, saveVars } from '../os/store'
import { evalString, type Val } from '../math/evaluate'
import { displayVal, errorText, nodeText } from '../math/format'
import { MathView } from '../math/render'
import { parse, type Node } from '../math/parser'
import { calcCtx, parseOpts, loadFuncs } from './shared'

interface Entry { input: string; inNode: Node | null; exact: Node | null; approx: Node | null; equal: boolean; err?: string; outText: string; exactText?: string }

export const TOOLBOX: MenuItem[] = [
  { label: 'Calculs', children: [
    { label: 'Valeur absolue', hint: '|x|', insert: 'abs(§)' },
    { label: 'Racine n-ième', hint: 'root(x,n)', insert: 'root(§,)' },
    { label: 'Logarithme base b', hint: 'log(x,b)', insert: 'log(§,)' },
    { label: 'Nombre dérivé', hint: 'diff(f,x,a)', insert: 'diff(§,x,)' },
    { label: 'Intégrale', hint: 'int(f,x,a,b)', insert: 'int(§,x,,)' },
    { label: 'Somme', hint: 'sum(f,k,a,b)', insert: 'sum(§,k,,)' },
    { label: 'Produit', hint: 'product(f,k,a,b)', insert: 'product(§,k,,)' },
  ] },
  { label: 'Nombres complexes', children: [
    { label: 'Unité imaginaire', hint: 'i', insert: 'i' },
    { label: 'Module', hint: 'abs(z)', insert: 'abs(§)' },
    { label: 'Argument', hint: 'arg(z)', insert: 'arg(§)' },
    { label: 'Partie réelle', hint: 're(z)', insert: 're(§)' },
    { label: 'Partie imaginaire', hint: 'im(z)', insert: 'im(§)' },
    { label: 'Conjugué', hint: 'conj(z)', insert: 'conj(§)' },
  ] },
  { label: 'Probabilités', children: [
    { label: 'Combinatoire', children: [
      { label: 'Combinaisons', hint: 'binomial(n,k)', insert: 'binomial(§,)' },
      { label: 'Arrangements', hint: 'permute(n,k)', insert: 'permute(§,)' },
      { label: 'Factorielle', hint: 'n!', insert: '!' },
    ] },
    { label: 'Loi normale', children: [
      { label: 'P(X≤a)', hint: 'normcdf(a,μ,σ)', insert: 'normcdf(§,0,1)' },
      { label: 'P(a≤X≤b)', hint: 'normcdfrange', insert: 'normcdfrange(§,,0,1)' },
      { label: 'Densité', hint: 'normpdf(x,μ,σ)', insert: 'normpdf(§,0,1)' },
      { label: 'Quantile', hint: 'invnorm(p,μ,σ)', insert: 'invnorm(§,0,1)' },
    ] },
    { label: 'Loi binomiale', children: [
      { label: 'P(X=k)', hint: 'binompdf(k,n,p)', insert: 'binompdf(§,,)' },
      { label: 'P(X≤k)', hint: 'binomcdf(k,n,p)', insert: 'binomcdf(§,,)' },
      { label: 'Quantile', hint: 'invbinom(p,n,q)', insert: 'invbinom(§,,)' },
    ] },
    { label: 'Loi de Poisson', children: [
      { label: 'P(X=k)', hint: 'poissonpdf(k,λ)', insert: 'poissonpdf(§,)' },
      { label: 'P(X≤k)', hint: 'poissoncdf(k,λ)', insert: 'poissoncdf(§,)' },
    ] },
    { label: 'Loi géométrique', children: [
      { label: 'P(X=k)', hint: 'geompdf(k,p)', insert: 'geompdf(§,)' },
      { label: 'P(X≤k)', hint: 'geomcdf(k,p)', insert: 'geomcdf(§,)' },
    ] },
    { label: 'Aléatoire', children: [
      { label: 'Réel dans [0;1[', hint: 'random()', insert: 'random()' },
      { label: 'Entier dans [a;b]', hint: 'randint(a,b)', insert: 'randint(§,)' },
    ] },
  ] },
  { label: 'Arithmétique', children: [
    { label: 'PGCD', hint: 'gcd(a,b)', insert: 'gcd(§,)' },
    { label: 'PPCM', hint: 'lcm(a,b)', insert: 'lcm(§,)' },
    { label: 'Décomposition', hint: 'factor(n)', insert: 'factor(§)' },
    { label: 'Reste', hint: 'rem(a,b)', insert: 'rem(§,)' },
    { label: 'Quotient', hint: 'quo(a,b)', insert: 'quo(§,)' },
  ] },
  { label: 'Matrices et vecteurs', children: [
    { label: 'Nouvelle matrice 2×2', hint: '[[a,b][c,d]]', insert: '[[§,][,]]' },
    { label: 'Nouvelle matrice 3×3', hint: '[[…][…][…]]', insert: '[[§,,][,,][,,]]' },
    { label: 'Déterminant', hint: 'det(M)', insert: 'det(§)' },
    { label: 'Inverse', hint: 'inverse(M)', insert: 'inverse(§)' },
    { label: 'Transposée', hint: 'transpose(M)', insert: 'transpose(§)' },
    { label: 'Trace', hint: 'trace(M)', insert: 'trace(§)' },
    { label: 'Identité', hint: 'identity(n)', insert: 'identity(§)' },
    { label: 'Forme échelonnée', hint: 'ref(M)', insert: 'ref(§)' },
    { label: 'Échelonnée réduite', hint: 'rref(M)', insert: 'rref(§)' },
    { label: 'Produit scalaire', hint: 'dot(u,v)', insert: 'dot(§,)' },
    { label: 'Produit vectoriel', hint: 'cross(u,v)', insert: 'cross(§,)' },
    { label: 'Norme', hint: 'norm(u)', insert: 'norm(§)' },
  ] },
  { label: 'Listes', children: [
    { label: 'Nouvelle liste', hint: '{…}', insert: '{§}' },
    { label: 'Somme', hint: 'sum(L)', insert: 'sum(§)' },
    { label: 'Produit', hint: 'product(L)', insert: 'product(§)' },
    { label: 'Moyenne', hint: 'mean(L)', insert: 'mean(§)' },
    { label: 'Médiane', hint: 'median(L)', insert: 'median(§)' },
    { label: 'Minimum', hint: 'min(L)', insert: 'min(§)' },
    { label: 'Maximum', hint: 'max(L)', insert: 'max(§)' },
    { label: 'Variance', hint: 'var(L)', insert: 'var(§)' },
    { label: 'Écart type', hint: 'stddev(L)', insert: 'stddev(§)' },
    { label: 'Écart type échantillon', hint: 'samplestddev(L)', insert: 'samplestddev(§)' },
    { label: 'Tri croissant', hint: 'sort(L)', insert: 'sort(§)' },
    { label: 'Taille', hint: 'dim(L)', insert: 'dim(§)' },
  ] },
  { label: 'Approximation', children: [
    { label: 'Partie entière', hint: 'floor(x)', insert: 'floor(§)' },
    { label: 'Plafond', hint: 'ceil(x)', insert: 'ceil(§)' },
    { label: 'Partie fractionnaire', hint: 'frac(x)', insert: 'frac(§)' },
    { label: 'Arrondi à n chiffres', hint: 'round(x,n)', insert: 'round(§,)' },
  ] },
  { label: 'Trigonométrie', children: [
    { label: 'Sinus hyperbolique', hint: 'sinh(x)', insert: 'sinh(§)' },
    { label: 'Cosinus hyperbolique', hint: 'cosh(x)', insert: 'cosh(§)' },
    { label: 'Tangente hyperbolique', hint: 'tanh(x)', insert: 'tanh(§)' },
    { label: 'Argument sinh', hint: 'asinh(x)', insert: 'asinh(§)' },
    { label: 'Argument cosh', hint: 'acosh(x)', insert: 'acosh(§)' },
    { label: 'Argument tanh', hint: 'atanh(x)', insert: 'atanh(§)' },
    { label: 'Sécante', hint: 'sec(x)', insert: 'sec(§)' },
    { label: 'Cosécante', hint: 'csc(x)', insert: 'csc(§)' },
    { label: 'Cotangente', hint: 'cot(x)', insert: 'cot(§)' },
  ] },
]

export function varMenu(): MenuItem[] {
  const items: MenuItem[] = []
  const names = Object.keys(vars).filter((k) => k !== 'ans').sort()
  if (names.length) items.push({ label: 'Variables', children: names.map((n) => ({ label: n, hint: describe(vars[n]), insert: n })) })
  const fs = loadFuncs().filter((f) => f.expr && (!f.kind || f.kind === 'f'))
  if (fs.length) items.push({ label: 'Fonctions', children: fs.map((f) => ({ label: `${f.name}(x)`, hint: f.expr, insert: f.name + '(§)' })) })
  items.push({ label: 'Dernier résultat', hint: 'ans', insert: 'ans' })
  if (!names.length) items.push({ label: 'Stocker : 5→a', hint: 'shift + xʸ', insert: '→' })
  return items
}
function describe(v: Val) {
  if (v.k === 'n') return v.im ? `${+v.re.toPrecision(6)}${v.im < 0 ? '-' : '+'}${+Math.abs(v.im).toPrecision(6)}i` : String(+v.re.toPrecision(8))
  if (v.k === 'l') return `liste (${v.v.length})`
  return `matrice ${v.r}×${v.c}`
}

type Sel = null | { i: number; part: 'in' | 'out' }

export default function Calculs() {
  const os = useOS()
  const s = useSettings()
  const [hist, setHist] = usePersistent<Entry[]>('calc:hist', [])
  const [inp, setInp] = useState<EditState>(edit())
  const [sel, setSel] = useState<Sel>(null)
  const box = useRef<HTMLDivElement>(null)
  const linear = s.writing === 'linear'

  useLayoutEffect(() => {
    const b = box.current
    if (!b) return
    if (!sel) { b.scrollTop = b.scrollHeight; return }
    const el = b.querySelector('.sel') as HTMLElement | null
    if (el) {
      const top = el.offsetTop, bottom = top + el.offsetHeight
      if (top < b.scrollTop) b.scrollTop = top - 4
      else if (bottom > b.scrollTop + b.clientHeight) b.scrollTop = bottom - b.clientHeight + 4
    }
  }, [sel, hist.length])

  function compute(src: string) {
    let text = src.trim()
    if (!text) {
      if (!hist.length) return
      text = hist[hist.length - 1].input
    }
    if (hist.length && /^[+×÷*/^²!→]/.test(text)) text = 'ans' + text
    if (!vars.ans) vars.ans = { k: 'n', re: 0, im: 0, ex: 0 }
    let inNode: Node | null = null
    try { inNode = parse(text, parseOpts) } catch { /* */ }
    const entry: Entry = { input: text, inNode, exact: null, approx: null, equal: true, outText: '' }
    try {
      const { node, val } = evalString(text, calcCtx(), parseOpts)
      const isFactor = node.t === 'call' && node.name === 'factor'
      const d = displayVal(val, fmtOpts(s), isFactor)
      entry.exact = d.exact; entry.approx = d.approx; entry.equal = d.equal
      entry.outText = d.text || nodeText(d.approx)
      entry.exactText = d.exact ? nodeText(d.exact) : undefined
      vars.ans = val
      saveVars()
    } catch (e) {
      const msg = errorText(e)
      if (msg === 'Erreur de syntaxe' || msg === "Nombre d'arguments" || msg === 'Erreur de dimension') { os.toast(msg); return }
      entry.err = msg
    }
    setHist((h) => [...h.slice(-79), entry])
    setInp(edit())
  }

  useKeys((ev) => {
    const r = resolve(ev, 'math')
    if (sel) {
      const e = hist[sel.i]
      if (!e) { setSel(null); return true }
      if (r.action === 'up') {
        if (sel.part === 'out') setSel({ i: sel.i, part: 'in' })
        else if (sel.i > 0) setSel({ i: sel.i - 1, part: 'out' })
        return true
      }
      if (r.action === 'down') {
        if (sel.part === 'in') setSel({ i: sel.i, part: 'out' })
        else if (sel.i < hist.length - 1) setSel({ i: sel.i + 1, part: 'in' })
        else setSel(null)
        return true
      }
      if (r.action === 'ok' || r.action === 'exe') {
        const t = sel.part === 'in' ? e.input : (e.err ? '' : (e.exactText && !linear ? e.exactText : e.outText))
        setInp((st) => insert(st, t.replace(/sqrt/g, '√')))
        setSel(null)
        return true
      }
      if (r.action === 'backspace') {
        const nh = hist.filter((_, i) => i !== sel.i)
        setHist(nh)
        setSel(nh.length ? { i: Math.min(sel.i, nh.length - 1), part: sel.part } : null)
        return true
      }
      if (r.action === 'clear') { os.confirm("Effacer tout l'historique ?", () => { setHist([]); setSel(null) }); return true }
      if (r.action === 'copy') { setClipboard(sel.part === 'in' ? e.input : e.outText); return true }
      if (r.action === 'back') { setSel(null); return true }
      if (r.action === 'left' || r.action === 'right') return true
      setSel(null)
      // toute autre touche reprend la saisie
    }
    switch (r.action) {
      case 'exe': case 'ok': compute(inp.text); return true
      case 'up': if (hist.length) setSel({ i: hist.length - 1, part: 'out' }); return true
      case 'down': return true
      case 'toolbox': os.openMenu({ title: 'Outils', items: TOOLBOX, onInsert: (t) => setInp((st) => insert(st, t)) }); return true
      case 'var': os.openMenu({ title: 'Variables', items: varMenu(), onInsert: (t) => setInp((st) => insert(st, t)) }); return true
      case 'xnt': setInp((st) => insert(st, 'x')); return true
      case 'copy': setClipboard(inp.text); return true
      case 'cut': setClipboard(inp.text); setInp(edit()); return true
      case 'paste': setInp((st) => insert(st, getClipboard())); return true
      case 'clear': if (!inp.text) { if (hist.length) os.confirm("Effacer tout l'historique ?", () => setHist([])) } else setInp(edit()); return true
      case 'back': if (inp.text) { setInp(edit()); return true } return false
    }
    const n = applyEdit(inp, r)
    if (n) { setInp(n); return true }
    return r.action === 'left' || r.action === 'right'
  })

  return (
    <>
      <div className="calc-hist" ref={box}>
        <div className="calc-spacer" />
        {hist.map((e, i) => (
          <div className="calc-item" key={i}>
            <div className={'calc-in' + (sel?.i === i && sel.part === 'in' ? ' sel' : '')}>
              {e.inNode ? <MathView node={e.inNode} linear={linear} /> : <span className="m">{e.input}</span>}
            </div>
            <div className={'calc-out' + (sel?.i === i && sel.part === 'out' ? ' sel' : '')}>
              {e.err ? <span className="err">{e.err}</span> : (
                <>
                  {e.exact && <MathView node={e.exact} linear={linear} />}
                  {e.exact && <span className="eq">{e.equal ? '=' : '≈'}</span>}
                  {e.approx && <MathView node={e.approx} linear={linear} className={e.exact ? 'approx' : ''} />}
                </>
              )}
            </div>
          </div>
        ))}
      </div>
      <div className="calc-input">
        <EditLine state={sel ? { text: inp.text, cursor: inp.text.length } : inp} />
      </div>
    </>
  )
}
