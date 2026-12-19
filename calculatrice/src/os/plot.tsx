// Tracés : repère, courbes, nuages de points.
import { useLayoutEffect, useRef } from 'react'
import { fmt } from '../apps/shared'

export interface Win { xmin: number; xmax: number; ymin: number; ymax: number }
export type Draw = (ctx: CanvasRenderingContext2D, w: number, h: number) => void

export function PlotCanvas({ draw, deps }: { draw: Draw; deps: unknown[] }) {
  const box = useRef<HTMLDivElement>(null)
  const cv = useRef<HTMLCanvasElement>(null)
  useLayoutEffect(() => {
    const b = box.current, c = cv.current
    if (!b || !c) return
    const w = b.clientWidth, h = b.clientHeight
    const scale = (b.getBoundingClientRect().width / w || 1) * (window.devicePixelRatio || 1)
    c.width = Math.round(w * scale); c.height = Math.round(h * scale)
    c.style.width = w + 'px'; c.style.height = h + 'px'
    const ctx = c.getContext('2d')!
    ctx.setTransform(scale, 0, 0, scale, 0, 0)
    ctx.clearRect(0, 0, w, h)
    ctx.fillStyle = '#fff'; ctx.fillRect(0, 0, w, h)
    draw(ctx, w, h)
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, deps)
  return <div className="graph" ref={box}><canvas ref={cv} /></div>
}

export const mapper = (win: Win, w: number, h: number) => ({
  X: (x: number) => ((x - win.xmin) / (win.xmax - win.xmin)) * w,
  Y: (y: number) => h - ((y - win.ymin) / (win.ymax - win.ymin)) * h,
  x: (px: number) => win.xmin + (px / w) * (win.xmax - win.xmin),
  y: (py: number) => win.ymin + ((h - py) / h) * (win.ymax - win.ymin),
})

export function niceStep(range: number, px: number, minPx = 34): number {
  const raw = range / Math.max(1, px / minPx)
  const p = Math.pow(10, Math.floor(Math.log10(raw)))
  const m = raw / p
  return (m <= 1 ? 1 : m <= 2 ? 2 : m <= 5 ? 5 : 10) * p
}

export function drawAxes(ctx: CanvasRenderingContext2D, win: Win, w: number, h: number, opts: { grid?: boolean; labels?: boolean; xLabelsOnly?: boolean } = {}) {
  const { X, Y } = mapper(win, w, h)
  const sx = niceStep(win.xmax - win.xmin, w), sy = niceStep(win.ymax - win.ymin, h, 26)
  ctx.lineWidth = 1
  if (opts.grid !== false) {
    ctx.strokeStyle = '#eef1f5'
    ctx.beginPath()
    for (let x = Math.ceil(win.xmin / sx) * sx; x <= win.xmax; x += sx) { const px = Math.round(X(x)) + 0.5; ctx.moveTo(px, 0); ctx.lineTo(px, h) }
    for (let y = Math.ceil(win.ymin / sy) * sy; y <= win.ymax; y += sy) { const py = Math.round(Y(y)) + 0.5; ctx.moveTo(0, py); ctx.lineTo(w, py) }
    ctx.stroke()
  }
  const ax = Math.round(Math.min(h - 1, Math.max(0, Y(0)))) + 0.5
  const ay = Math.round(Math.min(w - 1, Math.max(0, X(0)))) + 0.5
  ctx.strokeStyle = '#7b8794'
  ctx.beginPath(); ctx.moveTo(0, ax); ctx.lineTo(w, ax)
  if (!opts.xLabelsOnly) { ctx.moveTo(ay, 0); ctx.lineTo(ay, h) }
  ctx.stroke()
  if (opts.labels === false) return
  ctx.fillStyle = '#5f6b78'; ctx.font = '8.5px "IBM Plex Mono", monospace'
  ctx.textAlign = 'center'; ctx.textBaseline = 'top'
  ctx.beginPath()
  for (let x = Math.ceil(win.xmin / sx) * sx; x <= win.xmax + 1e-9; x += sx) {
    if (Math.abs(x) < sx / 2 && !opts.xLabelsOnly) continue
    const px = X(x)
    if (px < 8 || px > w - 8) continue
    ctx.moveTo(px, ax - 2); ctx.lineTo(px, ax + 2)
    const ly = ax + 3 > h - 11 ? ax - 12 : ax + 3
    ctx.fillText(fmtTick(x, sx), px, ly)
  }
  if (!opts.xLabelsOnly) {
    ctx.textAlign = 'left'; ctx.textBaseline = 'middle'
    for (let y = Math.ceil(win.ymin / sy) * sy; y <= win.ymax + 1e-9; y += sy) {
      if (Math.abs(y) < sy / 2) continue
      const py = Y(y)
      if (py < 7 || py > h - 7) continue
      ctx.moveTo(ay - 2, py); ctx.lineTo(ay + 2, py)
      const t = fmtTick(y, sy)
      const lx = ay + 4 + ctx.measureText(t).width > w ? ay - 4 - ctx.measureText(t).width : ay + 4
      ctx.fillText(t, lx, py)
    }
  }
  ctx.strokeStyle = '#7b8794'; ctx.stroke()
}
function fmtTick(v: number, step: number) {
  const d = Math.max(0, -Math.floor(Math.log10(step) + 1e-9))
  const s = Math.abs(v) >= 1e5 || (Math.abs(v) < 1e-3 && v !== 0) ? v.toExponential(1).replace('e+', 'ᴇ').replace('e', 'ᴇ') : v.toFixed(Math.min(d, 6))
  return s.replace('-', '−')
}

export function drawCurve(ctx: CanvasRenderingContext2D, f: (x: number) => number, win: Win, w: number, h: number, color: string, width = 1.8, from = -Infinity, to = Infinity) {
  const { X, Y, x: toX } = mapper(win, w, h)
  ctx.strokeStyle = color; ctx.lineWidth = width; ctx.lineJoin = 'round'; ctx.lineCap = 'round'
  ctx.beginPath()
  let pen = false, lastY = NaN
  const steps = w * 2
  const yr = win.ymax - win.ymin
  for (let i = 0; i <= steps; i++) {
    const x = toX((i / steps) * w)
    if (x < from || x > to) { pen = false; continue }
    const y = f(x)
    if (!isFinite(y)) { pen = false; lastY = NaN; continue }
    const py = Y(y)
    if (pen && Math.abs(y - lastY) > yr * 1.5) {
      // discontinuité probable : sous-échantillonnage
      const xm = toX(((i - 0.5) / steps) * w), ym = f(xm)
      if (!isFinite(ym) || Math.abs(ym - lastY) > yr || Math.abs(ym - y) > yr) pen = false
    }
    const cy = Math.max(-1e4, Math.min(1e4, py))
    if (pen) ctx.lineTo(X(x), cy); else ctx.moveTo(X(x), cy)
    pen = true; lastY = y
  }
  ctx.stroke()
}

export function drawParam(ctx: CanvasRenderingContext2D, fx: (t: number) => number, fy: (t: number) => number, t0: number, t1: number, win: Win, w: number, h: number, color: string) {
  const { X, Y } = mapper(win, w, h)
  ctx.strokeStyle = color; ctx.lineWidth = 1.8; ctx.lineJoin = 'round'
  ctx.beginPath()
  let pen = false
  const N = 1200
  for (let i = 0; i <= N; i++) {
    const t = t0 + (t1 - t0) * i / N
    const x = fx(t), y = fy(t)
    if (!isFinite(x) || !isFinite(y)) { pen = false; continue }
    if (pen) ctx.lineTo(X(x), Y(y)); else ctx.moveTo(X(x), Y(y))
    pen = true
  }
  ctx.stroke()
}

export function drawCursor(ctx: CanvasRenderingContext2D, px: number, py: number, color: string) {
  ctx.strokeStyle = '#1b232c'; ctx.lineWidth = 1
  ctx.setLineDash([2, 2])
  ctx.beginPath(); ctx.moveTo(px + 0.5, 0); ctx.lineTo(px + 0.5, 9999); ctx.stroke()
  ctx.setLineDash([])
  ctx.fillStyle = '#fff'; ctx.strokeStyle = color; ctx.lineWidth = 2
  ctx.beginPath(); ctx.arc(px, py, 4, 0, 7); ctx.fill(); ctx.stroke()
}

export function drawDot(ctx: CanvasRenderingContext2D, px: number, py: number, color: string, r = 2.6, square = false) {
  ctx.fillStyle = color
  ctx.beginPath()
  if (square) ctx.rect(px - r, py - r, 2 * r, 2 * r); else ctx.arc(px, py, r, 0, 7)
  ctx.fill()
}

// fenêtre automatique pour des fonctions sur [xmin, xmax]
export function autoY(fs: ((x: number) => number)[], xmin: number, xmax: number): [number, number] {
  const ys: number[] = []
  for (const f of fs) for (let i = 0; i <= 200; i++) { const y = f(xmin + (xmax - xmin) * i / 200); if (isFinite(y)) ys.push(y) }
  if (!ys.length) return [-5, 5]
  ys.sort((a, b) => a - b)
  let lo = ys[Math.floor(ys.length * 0.04)], hi = ys[Math.ceil(ys.length * 0.96) - 1]
  if (hi - lo < 1e-9) { lo -= 1; hi += 1 }
  const pad = (hi - lo) * 0.15
  lo -= pad; hi += pad
  if (lo > 0 && lo < (hi - lo) * 0.5) lo = -(hi - lo) * 0.06
  if (hi < 0 && -hi < (hi - lo) * 0.5) hi = (hi - lo) * 0.06
  return [lo, hi]
}

export function coord(label: string, v: number) { return <span><b>{label}=</b>{fmt(v)}</span> }
