import { useEffect, useRef, useState, type FormEvent } from 'react'
import { LAST_ID_KEY, useSession } from '../state/session'
import { Sheet } from './Sheet'
import { reauthUi, useReauthUi } from '../state/reauthUi'
import { toast } from '../fx'

const lastId = () => { try { return JSON.parse(localStorage.getItem(LAST_ID_KEY) ?? '""') as string } catch { return '' } }

/** Bandeau « session expirée » + panneau de reconnexion : on reste sur la page, les données restent affichées. */
export function Reauth() {
  const { expired, reauth } = useSession()
  const { dismissed: hidden, open } = useReauthUi()
  const setOpen = (v: boolean) => reauthUi.set({ open: v })
  const setHidden = (v: boolean) => reauthUi.set({ dismissed: v })
  const [id, setId] = useState(lastId)
  const [pw, setPw] = useState('')
  const [busy, setBusy] = useState(false)
  const [err, setErr] = useState('')
  // Glisser le bandeau vers le bas le fait disparaître (il revient à la prochaine expiration).
  const [dy, setDy] = useState(0)
  const drag = useRef<{ y: number; t: number; moved: boolean } | null>(null)
  useEffect(() => { if (!expired) setHidden(false) }, [expired])
  if (!expired) return null

  const onDown = (e: React.PointerEvent) => { drag.current = { y: e.clientY, t: e.timeStamp, moved: false }; (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId) }
  const onMove = (e: React.PointerEvent) => {
    const d = drag.current
    if (!d) return
    const v = e.clientY - d.y
    if (Math.abs(v) > 4) d.moved = true
    setDy(v > 0 ? v : v / 5)
  }
  const onUp = (e: React.PointerEvent) => {
    const d = drag.current
    drag.current = null
    if (!d) return
    const v = e.clientY - d.y
    const speed = v / Math.max(1, e.timeStamp - d.t)
    if (v > 40 || (v > 12 && speed > 0.4)) {
      setDy(160)
      window.setTimeout(() => { setHidden(true); setDy(0) }, 180)
    } else {
      setDy(0)
      if (!d.moved) setOpen(true)
    }
  }

  const submit = async (e: FormEvent) => {
    e.preventDefault()
    setBusy(true)
    setErr('')
    const problem = await reauth(id.trim(), pw)
    setBusy(false)
    if (problem) return setErr(problem)
    setPw('')
    setOpen(false)
    toast('Reconnecté')
  }

  return (
    <>
      {!hidden && <button className={`reauth-banner ${drag.current ? 'dragging' : ''}`}
        style={dy ? { transform: `translate(-50%, ${dy}px)`, opacity: Math.max(0, 1 - dy / 160) } : undefined}
        onPointerDown={onDown} onPointerMove={onMove} onPointerUp={onUp} onPointerCancel={onUp}
        onKeyDown={(e) => { if (e.key === 'Enter' || e.key === ' ') setOpen(true) }}>
        <span>Session expirée</span><b>Se reconnecter</b>
      </button>}
      <Sheet open={open} title="Se reconnecter" onClose={() => setOpen(false)}>
        <h2 className="sheet-title">Se reconnecter</h2>
        <p className="sheet-sub">École Directe a fermé ta session. Tes données restent affichées.</p>
        <form className="sheet-form" onSubmit={submit}>
          <label className="field"><span>Identifiant</span>
            <input value={id} onChange={(e) => setId(e.target.value)} autoComplete="username" autoCapitalize="none" autoCorrect="off" spellCheck={false} required />
          </label>
          <label className="field"><span>Mot de passe</span>
            <input type="password" value={pw} onChange={(e) => setPw(e.target.value)} autoComplete="current-password" autoFocus={!!id} required />
          </label>
          {err && <p className="error">{err}</p>}
          <button className="btn primary" disabled={busy}>{busy ? 'Connexion…' : 'Se reconnecter'}</button>
        </form>
      </Sheet>
    </>
  )
}
