// Affichage 2D des expressions (fractions, puissances, racines…).
import type { ReactNode } from 'react'
import type { Node } from './parser'

const prec = (n: Node): number => {
  switch (n.t) {
    case 'rel': case 'sto': return 0
    case 'bin': return n.op === '+' || n.op === '-' ? 1 : n.op === '^' ? 4 : 2
    case 'neg': return 1.5
    default: return 5
  }
}

const NAMES: Record<string, string> = {
  asin: 'arcsin', acos: 'arccos', atan: 'arctan', asinh: 'arsinh', acosh: 'arcosh', atanh: 'artanh',
}

function Paren({ children }: { children: ReactNode }) {
  return (
    <span className="m-pg">
      <svg className="m-paren" viewBox="0 0 6 20" preserveAspectRatio="none"><path d="M5 1 Q1 10 5 19" /></svg>
      <span className="m-pin">{children}</span>
      <svg className="m-paren" viewBox="0 0 6 20" preserveAspectRatio="none"><path d="M1 1 Q5 10 1 19" /></svg>
    </span>
  )
}
function Brace({ open, close, children }: { open: string; close: string; children: ReactNode }) {
  return <span className="m-row"><span className="m-op0">{open}</span>{children}<span className="m-op0">{close}</span></span>
}

function fmtNum(s: string) {
  // 1.5ᴇ-3 -> mantisse et exposant
  const i = s.indexOf('ᴇ')
  if (i < 0) return <span className="m-n">{s.replace('-', '−')}</span>
  return <span className="m-n">{s.slice(0, i).replace('-', '−')}<span className="m-e">ᴇ</span>{s.slice(i + 1).replace('-', '−')}</span>
}

export function renderNode(n: Node, linear = false): ReactNode {
  const r = (x: Node) => renderNode(x, linear)
  const wrap = (x: Node, p: number) => (prec(x) < p ? <Paren>{r(x)}</Paren> : r(x))
  const strip = (x: Node): Node => (x.t === 'paren' ? strip(x.a) : x)
  switch (n.t) {
    case 'num': return fmtNum(n.s)
    case 'text': return <span>{n.s}</span>
    case 'sym': return <span className={n.name.length === 1 && /[a-zA-Z]/.test(n.name) ? 'm-v' : 'm-c'}>{n.name === 'inf' ? '∞' : n.name}</span>
    case 'neg': return <span className="m-row"><span className="m-op0">−</span>{wrap(n.a, 2)}</span>
    case 'paren': return <Paren>{r(n.a)}</Paren>
    case 'post': return <span className="m-row">{wrap(n.a, 5)}<span className="m-op0">!</span></span>
    case 'sto': return <span className="m-row">{r(n.a)}<span className="m-op">→</span><span className="m-v">{n.name}</span></span>
    case 'rel': return <span className="m-row">{r(n.a)}<span className="m-op">{n.op}</span>{r(n.b)}</span>
    case 'list': return <Brace open="{" close="}">{n.items.map((x, i) => <span key={i} className="m-row">{i > 0 && <span className="m-op0">,</span>}{r(x)}</span>)}</Brace>
    case 'mat':
      return (
        <span className="m-pg">
          <span className="m-mb l" />
          <span className="m-mat" style={{ gridTemplateColumns: `repeat(${n.rows[0].length}, auto)` }}>
            {n.rows.flatMap((row, i) => row.map((x, j) => <span key={i + '-' + j} className="m-cell">{r(x)}</span>))}
          </span>
          <span className="m-mb r" />
        </span>
      )
    case 'bin': {
      if (n.op === '/' && !linear) {
        return (
          <span className="m-frac">
            <span className="m-fn">{r(strip(n.a))}</span>
            <span className="m-fd">{r(strip(n.b))}</span>
          </span>
        )
      }
      if (n.op === '^' && !linear) {
        return <span className="m-row">{wrap(n.a, 5)}<span className="m-sup">{r(strip(n.b))}</span></span>
      }
      const p = prec(n)
      const left = wrap(n.a, p)
      const right = n.op === '-' || n.op === '/' || n.op === '^' ? wrap(n.b, p + 0.5) : wrap(n.b, p)
      if (n.op === '*' && n.imp) return <span className="m-row">{left}{right}</span>
      const sym = n.op === '*' ? '×' : n.op === '-' ? '−' : n.op
      return <span className="m-row">{left}<span className={n.op === '^' ? 'm-op0' : 'm-op'}>{sym}</span>{right}</span>
    }
    case 'call': {
      if (!linear) {
        if (n.name === 'sqrt' && n.args.length === 1) return <Sqrt>{r(strip(n.args[0]))}</Sqrt>
        if (n.name === 'root' && n.args.length === 2) return <Sqrt index={r(n.args[1])}>{r(strip(n.args[0]))}</Sqrt>
        if (n.name === 'abs' && n.args.length === 1) return <span className="m-abs">{r(strip(n.args[0]))}</span>
        if (n.name === 'int' && n.args.length === 4) {
          return (
            <span className="m-row">
              <span className="m-big"><span className="m-lim t">{r(n.args[3])}</span><span className="m-int">∫</span><span className="m-lim b">{r(n.args[2])}</span></span>
              {r(n.args[0])}<span className="m-op0">&nbsp;d</span>{r(n.args[1])}
            </span>
          )
        }
        if ((n.name === 'sum' || n.name === 'product') && n.args.length === 4) {
          return (
            <span className="m-row">
              <span className="m-big"><span className="m-lim t">{r(n.args[3])}</span><span className="m-sig">{n.name === 'sum' ? 'Σ' : 'Π'}</span><span className="m-lim b">{r(n.args[1])}={r(n.args[2])}</span></span>
              <Paren>{r(n.args[0])}</Paren>
            </span>
          )
        }
        if (n.name === 'diff' && n.args.length === 3) {
          return (
            <span className="m-row">
              <span className="m-frac"><span className="m-fn">d</span><span className="m-fd">d{r(n.args[1])}</span></span>
              <Paren>{r(n.args[0])}</Paren>
              <span className="m-sub">{r(n.args[1])}={r(n.args[2])}</span>
            </span>
          )
        }
        if (n.name === 'binomial' && n.args.length === 2) {
          return <Paren><span className="m-frac nb"><span className="m-fn">{r(n.args[0])}</span><span className="m-fd">{r(n.args[1])}</span></span></Paren>
        }
      }
      const name = n.name === 'sqrt' ? '√' : NAMES[n.name] ?? n.name
      return <span className="m-row"><span className="m-f">{name}</span><Paren>{n.args.map((a, i) => <span key={i} className="m-row">{i > 0 && <span className="m-op0">,</span>}{r(a)}</span>)}</Paren></span>
    }
  }
  return null
}

function Sqrt({ children, index }: { children: ReactNode; index?: ReactNode }) {
  return (
    <span className="m-sqrt">
      {index && <span className="m-idx">{index}</span>}
      <svg className="m-rad" viewBox="0 0 10 20" preserveAspectRatio="none"><path d="M0.5 12 L3 11 L6 19 L9.5 0.8" /></svg>
      <span className="m-rc">{children}</span>
    </span>
  )
}

export function MathView({ node, linear, className }: { node: Node; linear?: boolean; className?: string }) {
  return <span className={'m ' + (className ?? '')}>{renderNode(node, linear)}</span>
}
