// Coque de la calculatrice Lyra : boîtier, écran, pavé et noyau du système.
import { Suspense, useCallback, useEffect, useLayoutEffect, useMemo, useRef, useState, type ReactNode } from 'react'
import { KEY_ROWS, physicalKey, resolve, type Alpha, type KeyName, type KeyEvent } from './os/keys'
import { OSContext, type Handler, type MenuSpec, type OS, type MenuItem } from './os/os'
import { useSettings } from './os/store'
import { APPS } from './apps/registry'
import { ICONS } from './apps/icons'
import { EditLine, Popup, useKeepVisible } from './os/ui'
import { applyEdit, edit, type EditState } from './os/editing'

type Overlay =
  | { k: 'menu'; spec: MenuSpec; stack: { items: MenuItem[]; idx: number; title: string }[] }
  | { k: 'toast'; msg: string }
  | { k: 'confirm'; msg: string; onYes: () => void; sel: 0 | 1 }
  | { k: 'prompt'; title: string; st: EditState; onDone: (v: string) => void; fresh: boolean }

function useBattery() {
  const [lvl, setLvl] = useState<number | null>(null)
  useEffect(() => {
    const nav = navigator as Navigator & { getBattery?: () => Promise<{ level: number; addEventListener: (e: string, f: () => void) => void }> }
    nav.getBattery?.().then((b) => { setLvl(b.level); b.addEventListener('levelchange', () => setLvl(b.level)) }).catch(() => {})
  }, [])
  return lvl ?? 1
}

function StatusBar({ title, mods }: { title: string; mods: { shift: boolean; alpha: Alpha } }) {
  const s = useSettings()
  const bat = useBattery()
  const unit = s.angle === 'rad' ? 'rad' : s.angle === 'deg' ? 'deg' : 'gra'
  const a = mods.alpha
  return (
    <div className="statusbar">
      <div className="sb-left">
        <span>{unit}</span>
        {mods.shift && <span className="sb-mod">⇧</span>}
        {a !== 'off' && <span className="sb-mod">{a === 'upper' || a === 'lockUpper' ? 'A' : 'a'}{a.startsWith('lock') ? '·' : ''}</span>}
      </div>
      <div className="sb-title">{title}</div>
      <div className="sb-right">
        {s.exam && <span className="sb-exam" title="Mode examen">EX</span>}
        <svg viewBox="0 0 22 11" className="battery">
          <rect x="0.6" y="0.6" width="18.2" height="9.8" rx="2.2" fill="none" stroke="currentColor" strokeWidth="1.2" />
          <rect x="19.4" y="3.3" width="1.8" height="4.4" rx=".8" fill="currentColor" />
          <rect x="2.2" y="2.2" width={Math.max(1.5, 15 * bat)} height="6.6" rx="1.2" fill="currentColor" />
        </svg>
      </div>
    </div>
  )
}

function Home({ sel, onPick }: { sel: number; onPick: (i: number) => void }) {
  const ref = useKeepVisible(sel)
  return (
    <div className="home" ref={ref}>
      {APPS.map((a, i) => (
        <div key={a.id} className={'home-app' + (i === sel ? ' sel' : '')} onClick={() => onPick(i)}>
          {ICONS[a.id]}
          <div className="home-name">{a.name}</div>
        </div>
      ))}
    </div>
  )
}

function MenuView({ ov }: { ov: Extract<Overlay, { k: 'menu' }> }) {
  const top = ov.stack[ov.stack.length - 1]
  const ref = useKeepVisible(top.idx)
  return (
    <div className="overlay right">
      <div className="menu">
        <div className="menu-title">{top.title}</div>
        <div className="menu-list" ref={ref}>
          {top.items.map((it, i) => (
            <div key={i} className={'menu-item' + (i === top.idx ? ' sel' : '')}>
              <div className="mi-label">{it.label}</div>
              {it.hint && <div className="mi-hint">{it.hint}</div>}
              {it.children && <svg className="chev" viewBox="0 0 8 12"><path d="M2 1.5 L6.5 6 L2 10.5" /></svg>}
            </div>
          ))}
        </div>
      </div>
    </div>
  )
}

const KEY_CLASS: Record<string, string> = { mod: 'k-mod', num: 'k-num', op: 'k-op', exe: 'k-exe' }

function Key({ k, onPress, lit }: { k: (typeof KEY_ROWS)[number][number]; onPress: (n: KeyName) => void; lit?: boolean }) {
  return (
    <div className={'key-wrap'}>
      <div className="key-labels">
        <span className="kl-shift">{k.shift ?? ''}</span>
        <span className="kl-alpha">{k.alpha ?? ''}</span>
      </div>
      <button
        className={'key ' + (KEY_CLASS[k.kind ?? ''] ?? 'k-fn') + (lit ? ' lit' : '') + ' key-' + k.key}
        onPointerDown={(e) => { e.preventDefault(); onPress(k.key) }}
      >
        {k.main}
      </button>
    </div>
  )
}

export default function App() {
  const settings = useSettings()
  const [appId, setAppId] = useState<string | null>(null)
  const [homeSel, setHomeSel] = useState(0)
  const [overlay, setOverlay] = useState<Overlay | null>(null)
  const [mods, setMods] = useState<{ shift: boolean; alpha: Alpha }>({ shift: false, alpha: 'off' })
  const [title, setTitle] = useState<string | null>(null)
  const [power, setPower] = useState<'on' | 'dim' | 'off'>('on')
  const handler = useRef<Handler | null>(null)
  const lastAct = useRef(Date.now())
  const modsRef = useRef(mods); modsRef.current = mods
  const ovRef = useRef(overlay); ovRef.current = overlay
  const appRef = useRef(appId); appRef.current = appId
  const powerRef = useRef(power); powerRef.current = power
  const homeSelRef = useRef(homeSel); homeSelRef.current = homeSel

  const app = APPS.find((a) => a.id === appId)

  const os: OS = useMemo(() => ({
    openMenu: (spec) => setOverlay({ k: 'menu', spec, stack: [{ items: spec.items, idx: 0, title: spec.title }] }),
    toast: (msg) => setOverlay({ k: 'toast', msg }),
    confirm: (msg, onYes) => setOverlay({ k: 'confirm', msg, onYes, sel: 0 }),
    prompt: (title, initial, onDone) => setOverlay({ k: 'prompt', title, st: edit(initial), onDone, fresh: initial !== '' }),
    goHome: () => { setAppId(null); setTitle(null) },
    openApp: (id) => { setTitle(null); setAppId(id) },
    handler,
    setTitle,
    get mods() { return modsRef.current },
  }), [])

  // Mise en veille
  useEffect(() => {
    const t = setInterval(() => {
      if (!settings.sleep || powerRef.current === 'off') return
      const idle = Date.now() - lastAct.current
      if (idle > settings.sleep * 60000) setPower('off')
      else if (idle > settings.sleep * 60000 - 15000) setPower('dim')
    }, 1000)
    return () => clearInterval(t)
  }, [settings.sleep])

  const handleOverlay = useCallback((ev: KeyEvent) => {
    const ov = ovRef.current!
    const r = resolve(ev, ov.k === 'prompt' ? 'math' : 'nav')
    if (ov.k === 'toast') { if (['ok', 'back', 'exe'].includes(r.action) || true) setOverlay(null); return }
    if (ov.k === 'confirm') {
      if (r.action === 'left' || r.action === 'right') setOverlay({ ...ov, sel: ov.sel ? 0 : 1 })
      else if (r.action === 'ok' || r.action === 'exe') { setOverlay(null); if (ov.sel === 0) ov.onYes() }
      else if (r.action === 'back') setOverlay(null)
      return
    }
    if (ov.k === 'prompt') {
      if (r.action === 'ok' || r.action === 'exe') { setOverlay(null); ov.onDone(ov.st.text); return }
      if (r.action === 'back') { setOverlay(null); return }
      // la valeur proposée est remplacée par la première saisie
      const base = ov.fresh && (r.action === 'text' || r.action === 'paste' || r.action === 'xnt') ? edit() : ov.st
      const st = applyEdit(base, r)
      if (st) setOverlay({ ...ov, st, fresh: false })
      else if (ov.fresh) setOverlay({ ...ov, fresh: false })
      return
    }
    // menu
    const stack = ov.stack.slice()
    const top = { ...stack[stack.length - 1] }
    stack[stack.length - 1] = top
    const n = top.items.length
    if (r.action === 'up') top.idx = (top.idx - 1 + n) % n
    else if (r.action === 'down') top.idx = (top.idx + 1) % n
    else if (r.action === 'pageUp') top.idx = 0
    else if (r.action === 'pageDown') top.idx = n - 1
    else if (r.action === 'ok' || r.action === 'exe' || r.action === 'right') {
      const it = top.items[top.idx]
      if (it.children) stack.push({ items: it.children, idx: 0, title: typeof it.label === 'string' ? it.label : ov.spec.title })
      else if (r.action !== 'right') {
        setOverlay(null)
        if (it.run) it.run()
        else if (it.insert != null) ov.spec.onInsert?.(it.insert)
        return
      }
    } else if (r.action === 'back' || r.action === 'left') {
      if (stack.length === 1) { setOverlay(null); return }
      stack.pop()
    } else if (r.action === 'toolbox' || r.action === 'var') { setOverlay(null); return }
    else return
    setOverlay({ ...ov, stack })
  }, [])

  const press = useCallback((key: KeyName | 'char', char?: string) => {
    lastAct.current = Date.now()
    if (powerRef.current !== 'on') {
      const wasOff = powerRef.current === 'off'
      setPower('on')
      if (wasOff || key === 'power') return
    }
    if (key === 'power') { setPower('off'); setOverlay(null); return }
    const m = modsRef.current
    if (key === 'shift') { setMods({ ...m, shift: !m.shift }); return }
    if (key === 'alpha') {
      let a: Alpha
      if (m.shift) a = m.alpha === 'upper' ? 'lockUpper' : 'upper'
      else a = m.alpha === 'off' ? 'lower' : m.alpha === 'lower' ? 'lockLower' : m.alpha === 'upper' ? 'lockUpper' : 'off'
      setMods({ shift: false, alpha: a })
      return
    }
    const ev: KeyEvent = { key, shift: m.shift, alpha: m.alpha, char }
    if (m.shift || m.alpha === 'lower' || m.alpha === 'upper') setMods({ shift: false, alpha: m.alpha.startsWith('lock') ? m.alpha : 'off' })
    if (key === 'home') { setOverlay(null); setAppId(null); setTitle(null); return }
    if (ovRef.current) { handleOverlay(ev); return }
    if (!appRef.current) {
      const r = resolve(ev, 'nav')
      const n = APPS.length, i = homeSelRef.current
      if (r.action === 'left') setHomeSel(Math.max(0, i - 1))
      else if (r.action === 'right') setHomeSel(Math.min(n - 1, i + 1))
      else if (r.action === 'up') setHomeSel(i >= 3 ? i - 3 : i)
      else if (r.action === 'down') setHomeSel(Math.min(n - 1, i + 3))
      else if (r.action === 'ok' || r.action === 'exe') setAppId(APPS[i].id)
      return
    }
    const handled = handler.current?.(ev)
    if (!handled && key === 'back') { setAppId(null); setTitle(null) }
  }, [handleOverlay])

  // clavier physique
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      const k = physicalKey(e)
      if (!k) return
      e.preventDefault()
      press(k.key, k.char)
    }
    window.addEventListener('keydown', onKey)
    return () => window.removeEventListener('keydown', onKey)
  }, [press])

  // mise à l'échelle de l'écran 320×240
  const bezel = useRef<HTMLDivElement>(null)
  const [scale, setScale] = useState(1)
  useLayoutEffect(() => {
    const el = bezel.current
    if (!el) return
    const ro = new ResizeObserver(() => setScale(el.clientWidth / 320))
    ro.observe(el)
    return () => ro.disconnect()
  }, [])

  const ov = overlay
  let overlayNode: ReactNode = null
  if (ov?.k === 'menu') overlayNode = <MenuView ov={ov} />
  else if (ov?.k === 'toast') overlayNode = <Popup className="toast">{ov.msg}</Popup>
  else if (ov?.k === 'confirm') overlayNode = (
    <Popup className="confirm">
      <div className="confirm-msg">{ov.msg}</div>
      <div className="confirm-btns">
        <div className={'btn' + (ov.sel === 0 ? ' sel' : '')}>Confirmer</div>
        <div className={'btn' + (ov.sel === 1 ? ' sel' : '')}>Annuler</div>
      </div>
    </Popup>
  )
  else if (ov?.k === 'prompt') overlayNode = (
    <Popup title={ov.title} className="prompt"><EditLine state={ov.st} className={'field' + (ov.fresh ? ' allsel' : '')} /></Popup>
  )

  const screenFilter = [
    `brightness(${power === 'dim' ? 0.35 : settings.brightness * 0.75 + 0.25})`,
    settings.invert ? 'invert(1) hue-rotate(180deg)' : '',
    settings.contrast ? 'contrast(1.25)' : '',
  ].join(' ')

  return (
    <OSContext.Provider value={os}>
      <div className="stage">
        <div className="body">
          <div className="brand">
            <svg viewBox="0 0 40 14" className="brand-mark"><path d="M3 11 L12 3 L21 8 L30 4 L37 10" fill="none" stroke="currentColor" strokeWidth="1.2" /><circle cx="3" cy="11" r="1.7" /><circle cx="12" cy="3" r="2.2" /><circle cx="21" cy="8" r="1.5" /><circle cx="30" cy="4" r="1.8" /><circle cx="37" cy="10" r="1.4" /></svg>
            <span>LYRA</span>
            <span className={'led' + (settings.exam ? ' on' : '')} />
          </div>
          <div className="bezel" ref={bezel}>
            <div className={'screen-wrap' + (power === 'off' ? ' off' : '')}>
              <div className="screen" style={{ transform: `scale(${scale})`, filter: screenFilter }}>
                <StatusBar title={title ?? app?.title ?? 'APPLICATIONS'} mods={mods} />
                <div className="content">
                  {app ? (
                    <Suspense fallback={<div className="loading" />}>
                      <app.C key={app.id} />
                    </Suspense>
                  ) : (
                    <Home sel={homeSel} onPick={(i) => { if (i === homeSel) setAppId(APPS[i].id); else setHomeSel(i) }} />
                  )}
                  {overlayNode}
                </div>
              </div>
            </div>
          </div>

          <div className="nav">
            <div className="dpad">
              {(['up', 'right', 'down', 'left'] as const).map((d) => (
                <button key={d} className={'dp dp-' + d} onPointerDown={(e) => { e.preventDefault(); press(d) }} aria-label={d}>
                  <svg viewBox="0 0 10 10"><path d="M2 6.5 L5 3.5 L8 6.5" /></svg>
                </button>
              ))}
              <div className="dp-center" />
            </div>
            <div className="nav-mid">
              <button className="nb nb-home" onPointerDown={(e) => { e.preventDefault(); press('home') }} aria-label="Accueil">
                <svg viewBox="0 0 20 20"><path d="M4 9.5 L10 4.5 L16 9.5 V16 H12 V12 H8 V16 H4 Z" /></svg>
              </button>
              <button className="nb nb-power" onPointerDown={(e) => { e.preventDefault(); press('power') }} aria-label="Marche/arrêt">
                <svg viewBox="0 0 20 20"><path d="M10 3 V10 M6 5.8 A6 6 0 1 0 14 5.8" /></svg>
              </button>
            </div>
            <div className="nav-right">
              <button className="nb nb-ok" onPointerDown={(e) => { e.preventDefault(); press('ok') }}>OK</button>
              <button className="nb nb-back" onPointerDown={(e) => { e.preventDefault(); press('back') }} aria-label="Retour">
                <svg viewBox="0 0 20 20"><path d="M8 5 L4 9 L8 13 M4 9 H12 A4 4 0 0 1 12 17 H9" /></svg>
              </button>
            </div>
          </div>

          <div className="keypad">
            {KEY_ROWS.map((row, i) => (
              <div key={i} className={'krow ' + (row.length === 6 ? 'six' : 'five')}>
                {row.map((k) => (
                  <Key key={k.key} k={k} onPress={press} lit={(k.key === 'shift' && mods.shift) || (k.key === 'alpha' && mods.alpha !== 'off')} />
                ))}
              </div>
            ))}
          </div>
        </div>
      </div>
    </OSContext.Provider>
  )
}
