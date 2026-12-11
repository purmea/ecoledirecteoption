import { useEffect, useRef } from 'react'
import { LAND } from './land'

export interface GeoPoint { lat: number; lon: number; city?: string | null; country?: string | null; device?: string; at?: number }

const DEVICE_COLORS: Record<string, [number, number, number]> = {
  web: [56, 189, 248], android: [52, 211, 153], ios: [167, 139, 250],
}

/** Globe « planète en points » rendu en canvas : continents + points de connexion, rotation fluide. */
export function Globe({ points }: { points: GeoPoint[] }) {
  const canvasRef = useRef<HTMLCanvasElement>(null)
  const ptsRef = useRef(points)
  ptsRef.current = points
  const rot = useRef(200)          // longitude de départ (centre ~ Europe/Afrique)
  const spin = useRef(true)
  const drag = useRef<{ x: number; last: number } | null>(null)

  useEffect(() => {
    const canvas = canvasRef.current!
    const ctx = canvas.getContext('2d')!
    let raf = 0
    const tilt = -18 * Math.PI / 180   // léger basculement de l'axe
    const cosT = Math.cos(tilt), sinT = Math.sin(tilt)
    let last = performance.now()

    const land = LAND

    function resize() {
      const dpr = Math.min(2, window.devicePixelRatio || 1)
      const w = canvas.clientWidth || 320
      canvas.width = Math.round(w * dpr)
      canvas.height = Math.round(w * dpr)
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0)
      return w
    }
    let size = resize()
    const ro = new ResizeObserver(() => { size = resize() })
    ro.observe(canvas)

    function frame(now: number) {
      const dt = now - last; last = now
      if (spin.current && !drag.current) rot.current = (rot.current + dt * 0.012) % 360

      const w = size, C = w / 2, R = w * 0.44
      ctx.clearRect(0, 0, w, w)

      // Atmosphère
      const atmo = ctx.createRadialGradient(C, C, R * 0.72, C, C, R * 1.18)
      atmo.addColorStop(0, 'rgba(56,189,248,0)')
      atmo.addColorStop(0.72, 'rgba(56,189,248,0.10)')
      atmo.addColorStop(1, 'rgba(56,189,248,0)')
      ctx.fillStyle = atmo
      ctx.beginPath(); ctx.arc(C, C, R * 1.18, 0, 7); ctx.fill()

      // Océan (sphère)
      const sea = ctx.createRadialGradient(C - R * 0.3, C - R * 0.35, R * 0.1, C, C, R)
      sea.addColorStop(0, '#16314f')
      sea.addColorStop(0.65, '#0c1b30')
      sea.addColorStop(1, '#060d19')
      ctx.save()
      ctx.beginPath(); ctx.arc(C, C, R, 0, 7); ctx.closePath(); ctx.clip()
      ctx.fillStyle = sea; ctx.fillRect(0, 0, w, w)

      const rotRad = rot.current * Math.PI / 180

      // Continents en points
      for (let i = 0; i < land.length; i += 2) {
        const φ = land[i] * Math.PI / 180
        const λ = land[i + 1] * Math.PI / 180 + rotRad
        const cx = Math.cos(φ)
        let x = cx * Math.sin(λ)
        let y = Math.sin(φ)
        let z = cx * Math.cos(λ)
        // basculement de l'axe (rotation autour de X)
        const y2 = y * cosT - z * sinT
        const z2 = y * sinT + z * cosT
        y = y2; z = z2
        if (z < 0) continue
        const sx = C + x * R, sy = C - y * R
        const depth = 0.35 + 0.65 * z
        ctx.globalAlpha = 0.25 + 0.55 * z
        ctx.fillStyle = '#5f8fd6'
        const r = 0.9 * depth
        ctx.beginPath(); ctx.arc(sx, sy, r, 0, 7); ctx.fill()
      }
      ctx.globalAlpha = 1

      // Ombre du terminateur (côté droit plus sombre) pour le volume
      const shade = ctx.createLinearGradient(C - R, 0, C + R, 0)
      shade.addColorStop(0, 'rgba(0,0,0,0)')
      shade.addColorStop(1, 'rgba(0,0,0,0.38)')
      ctx.fillStyle = shade; ctx.fillRect(0, 0, w, w)
      ctx.restore()

      // Liseré du globe
      ctx.strokeStyle = 'rgba(120,170,230,0.4)'; ctx.lineWidth = 1
      ctx.beginPath(); ctx.arc(C, C, R, 0, 7); ctx.stroke()

      // Points de connexion
      const pts = ptsRef.current
      const pulse = 0.6 + 0.4 * Math.sin(now / 500)
      for (const p of pts) {
        const φ = p.lat * Math.PI / 180
        const λ = p.lon * Math.PI / 180 + rotRad
        const cx = Math.cos(φ)
        const x = cx * Math.sin(λ)
        let y = Math.sin(φ)
        let z = cx * Math.cos(λ)
        const y2 = y * cosT - z * sinT
        const z2 = y * sinT + z * cosT
        y = y2; z = z2
        if (z < -0.02) continue
        const sx = C + x * R, sy = C - y * R
        const [cr, cg, cb] = DEVICE_COLORS[p.device ?? 'web'] ?? DEVICE_COLORS.web
        const vis = Math.max(0, Math.min(1, (z + 0.1) / 0.5))
        // Halo
        const glow = ctx.createRadialGradient(sx, sy, 0, sx, sy, 9 * pulse)
        glow.addColorStop(0, `rgba(${cr},${cg},${cb},${0.5 * vis})`)
        glow.addColorStop(1, `rgba(${cr},${cg},${cb},0)`)
        ctx.fillStyle = glow
        ctx.beginPath(); ctx.arc(sx, sy, 9 * pulse, 0, 7); ctx.fill()
        // Cœur
        ctx.fillStyle = `rgba(${cr},${cg},${cb},${vis})`
        ctx.beginPath(); ctx.arc(sx, sy, 2.4, 0, 7); ctx.fill()
        ctx.fillStyle = `rgba(255,255,255,${0.8 * vis})`
        ctx.beginPath(); ctx.arc(sx, sy, 0.9, 0, 7); ctx.fill()
      }

      raf = requestAnimationFrame(frame)
    }
    raf = requestAnimationFrame(frame)
    return () => { cancelAnimationFrame(raf); ro.disconnect() }
  }, [])

  return (
    <div className="globe-wrap">
      <canvas ref={canvasRef} className="globe"
        onPointerDown={(e) => { drag.current = { x: e.clientX, last: rot.current }; spin.current = false }}
        onPointerMove={(e) => { if (drag.current) rot.current = drag.current.last + (e.clientX - drag.current.x) * 0.5 }}
        onPointerUp={() => { drag.current = null; spin.current = true }}
        onPointerLeave={() => { drag.current = null; spin.current = true }}
      />
      <p className="globe-legend">
        <span><i style={{ background: 'rgb(56,189,248)' }} />Web</span>
        <span><i style={{ background: 'rgb(52,211,153)' }} />Android</span>
        <span><i style={{ background: 'rgb(167,139,250)' }} />iOS</span>
      </p>
    </div>
  )
}
