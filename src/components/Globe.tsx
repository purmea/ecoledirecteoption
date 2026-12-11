import { useEffect, useMemo, useRef, useState } from 'react'

export interface GeoPoint { lat: number; lon: number; city?: string | null; country?: string | null; device?: string; at?: number }

const R = 150          // rayon du globe (coordonnées SVG)
const SIZE = 340       // viewBox
const C = SIZE / 2

/** Projection orthographique : (lat, lon) → point à la surface d'une sphère vue de face. */
function project(lat: number, lon: number, rot: number) {
  const φ = (lat * Math.PI) / 180
  const λ = ((lon + rot) * Math.PI) / 180
  const x = Math.cos(φ) * Math.sin(λ)
  const y = Math.sin(φ)
  const z = Math.cos(φ) * Math.cos(λ)
  return { x: C + x * R, y: C - y * R, front: z >= 0 } // front = face visible
}

/** Méridiens + parallèles, pour donner le relief d'une planète. */
function graticule(rot: number) {
  const paths: string[] = []
  for (let lon = -180; lon < 180; lon += 30) {
    const pts: string[] = []
    for (let lat = -90; lat <= 90; lat += 6) { const p = project(lat, lon, rot); if (p.front) pts.push(`${p.x.toFixed(1)},${p.y.toFixed(1)}`) }
    if (pts.length > 1) paths.push('M' + pts.join('L'))
  }
  for (let lat = -60; lat <= 60; lat += 30) {
    const pts: string[] = []
    for (let lon = -180; lon <= 180; lon += 6) { const p = project(lat, lon, rot); if (p.front) pts.push(`${p.x.toFixed(1)},${p.y.toFixed(1)}`) }
    if (pts.length > 1) paths.push('M' + pts.join('L'))
  }
  return paths
}

const DEVICE_COLORS: Record<string, string> = { web: '#38bdf8', android: '#34d399', ios: '#a78bfa' }

/** Globe tournant avec des points de connexion. Léger, sans dépendance ni données de carte. */
export function Globe({ points }: { points: GeoPoint[] }) {
  const [rot, setRot] = useState(0)
  const raf = useRef(0)
  const paused = useRef(false)
  useEffect(() => {
    let last = performance.now()
    const tick = (t: number) => {
      const dt = t - last; last = t
      if (!paused.current) setRot((r) => (r + dt * 0.006) % 360) // ~22°/s
      raf.current = requestAnimationFrame(tick)
    }
    raf.current = requestAnimationFrame(tick)
    return () => cancelAnimationFrame(raf.current)
  }, [])

  const lines = useMemo(() => graticule(rot), [rot])
  const projected = points.map((p) => ({ ...p, ...project(p.lat, p.lon, rot) }))

  return (
    <div className="globe-wrap"
      onPointerDown={() => { paused.current = true }}
      onPointerUp={() => { paused.current = false }}
      onPointerLeave={() => { paused.current = false }}>
      <svg viewBox={`0 0 ${SIZE} ${SIZE}`} className="globe" role="img" aria-label="Carte des connexions">
        <defs>
          <radialGradient id="g-sphere" cx="38%" cy="32%" r="75%">
            <stop offset="0%" stopColor="#1b2b4b" />
            <stop offset="70%" stopColor="#0d1526" />
            <stop offset="100%" stopColor="#060a14" />
          </radialGradient>
          <radialGradient id="g-glow" cx="50%" cy="50%" r="50%">
            <stop offset="0%" stopColor="#38bdf8" stopOpacity="0.9" />
            <stop offset="100%" stopColor="#38bdf8" stopOpacity="0" />
          </radialGradient>
        </defs>
        <circle cx={C} cy={C} r={R + 14} fill="url(#g-glow)" opacity="0.25" />
        <circle cx={C} cy={C} r={R} fill="url(#g-sphere)" stroke="rgba(120,160,220,0.35)" strokeWidth="1" />
        {lines.map((d, i) => <path key={i} d={d} fill="none" stroke="rgba(120,170,230,0.18)" strokeWidth="0.8" />)}
        {projected.filter((p) => p.front).map((p, i) => (
          <g key={i} opacity={Math.max(0.35, p.front ? 1 : 0)}>
            <circle cx={p.x} cy={p.y} r="5.5" fill={DEVICE_COLORS[p.device ?? 'web'] ?? '#38bdf8'} opacity="0.2" />
            <circle cx={p.x} cy={p.y} r="2.4" fill={DEVICE_COLORS[p.device ?? 'web'] ?? '#38bdf8'}>
              <animate attributeName="opacity" values="1;0.5;1" dur="2.2s" repeatCount="indefinite" begin={`${(i % 10) * 0.2}s`} />
            </circle>
          </g>
        ))}
      </svg>
      <p className="globe-legend">
        <span><i style={{ background: DEVICE_COLORS.web }} />Web</span>
        <span><i style={{ background: DEVICE_COLORS.android }} />Android</span>
        <span><i style={{ background: DEVICE_COLORS.ios }} />iOS</span>
      </p>
    </div>
  )
}
