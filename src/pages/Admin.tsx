import { useEffect, useState } from 'react'
import { API_BASE } from '../api/client'
import { Globe, type GeoPoint } from '../components/Globe'

interface Summary {
  since: string
  totalHits: number
  uniqueVisitors: number
  activeToday: number
  hitsToday: number
  byDevice: Record<string, number>
  topCountries: { code: string; n: number }[]
  topCities: { country: string; city: string; n: number }[]
  last7: { day: string; hits: number }[]
  points: GeoPoint[]
}

const KEY = 'edo:admin-key'

/** Code pays ISO → drapeau emoji. */
const flag = (code: string) => code.length === 2 ? String.fromCodePoint(...[...code.toUpperCase()].map((c) => 0x1f1e6 + c.charCodeAt(0) - 65)) : '🏳️'
const COUNTRY: Record<string, string> = { FR: 'France', BE: 'Belgique', CH: 'Suisse', CA: 'Canada', MA: 'Maroc', DE: 'Allemagne', ES: 'Espagne', GB: 'Royaume-Uni', US: 'États-Unis', IT: 'Italie', PT: 'Portugal', LU: 'Luxembourg', NL: 'Pays-Bas', TN: 'Tunisie', DZ: 'Algérie', JP: 'Japon', CN: 'Chine', SN: 'Sénégal', CI: 'Côte d’Ivoire', CM: 'Cameroun', RE: 'La Réunion', GP: 'Guadeloupe', MQ: 'Martinique', GF: 'Guyane' }
const DEVICE_LABEL: Record<string, string> = { web: 'Web', android: 'Android', ios: 'iOS' }

/** Aperçu fictif (quand le serveur n'est pas joignable, ex. démo statique). */
function demoSummary(): Summary {
  const cities = [
    { country: 'FR', city: 'Paris', lat: 48.9, lon: 2.3, n: 142 },
    { country: 'FR', city: 'Lyon', lat: 45.8, lon: 4.8, n: 73 },
    { country: 'FR', city: 'Marseille', lat: 43.3, lon: 5.4, n: 51 },
    { country: 'FR', city: 'Lille', lat: 50.6, lon: 3.1, n: 44 },
    { country: 'FR', city: 'Bordeaux', lat: 44.8, lon: -0.6, n: 38 },
    { country: 'BE', city: 'Bruxelles', lat: 50.8, lon: 4.4, n: 22 },
    { country: 'CH', city: 'Genève', lat: 46.2, lon: 6.1, n: 14 },
    { country: 'CA', city: 'Montréal', lat: 45.5, lon: -73.6, n: 9 },
    { country: 'MA', city: 'Casablanca', lat: 33.6, lon: -7.6, n: 7 },
  ]
  const devices = ['web', 'web', 'android', 'android', 'android', 'ios']
  const points: GeoPoint[] = cities.flatMap((c, ci) => [...Array(Math.min(12, Math.ceil(c.n / 12)))].map((_, i) => ({
    lat: c.lat + (Math.random() - 0.5) * 2, lon: c.lon + (Math.random() - 0.5) * 2, city: c.city, country: c.country, device: devices[(ci + i) % devices.length], at: Date.now(),
  })))
  return {
    since: new Date(Date.now() - 1000 * 60 * 60 * 24 * 23).toISOString(),
    totalHits: 1287, uniqueVisitors: 436, activeToday: 58, hitsToday: 94,
    byDevice: { web: 712, android: 441, ios: 134 },
    topCountries: [...new Map(cities.map((c) => [c.country, 0])).keys()].map((code) => ({ code, n: cities.filter((c) => c.country === code).reduce((s, c) => s + c.n, 0) })).sort((a, b) => b.n - a.n),
    topCities: cities.map(({ country, city, n }) => ({ country, city, n })),
    last7: [...Array(7)].map((_, i) => ({ day: new Date(Date.now() - (6 - i) * 864e5).toISOString().slice(0, 10), hits: [68, 91, 77, 103, 84, 112, 94][i] })),
    points,
  }
}

export function Admin() {
  const [key, setKey] = useState(() => { try { return localStorage.getItem(KEY) ?? '' } catch { return '' } })
  const [input, setInput] = useState('')
  const [data, setData] = useState<Summary | null>(null)
  const [error, setError] = useState<string | null>(null)
  const [loading, setLoading] = useState(false)
  const [demo, setDemo] = useState(false)

  const load = async (k: string) => {
    setLoading(true); setError(null)
    try {
      const res = await fetch(`${API_BASE}/stats/summary`, { headers: { 'X-Admin-Key': k } })
      const json = await res.json().catch(() => ({}))
      if (!res.ok) throw new Error(json.error ?? `Erreur ${res.status}`)
      setData(json); setDemo(false)
      try { localStorage.setItem(KEY, k) } catch { /* */ }
      setKey(k)
    } catch (e) {
      setError(e instanceof Error ? e.message : 'Serveur injoignable')
    } finally { setLoading(false) }
  }

  useEffect(() => { if (key) void load(key) }, []) // eslint-disable-line react-hooks/exhaustive-deps

  const logout = () => { try { localStorage.removeItem(KEY) } catch { /* */ }; setKey(''); setData(null); setDemo(false) }
  const showDemo = () => { setData(demoSummary()); setDemo(true); setError(null) }

  if (!data) {
    return (
      <div className="admin-gate">
        <h1>Tableau de bord</h1>
        <p className="admin-sub">Accès réservé. Entre la clé admin.</p>
        <form onSubmit={(e) => { e.preventDefault(); if (input) void load(input) }}>
          <input type="password" value={input} onChange={(e) => setInput(e.target.value)} placeholder="Clé admin" autoFocus />
          <button className="btn primary" disabled={loading || !input}>{loading ? 'Connexion…' : 'Entrer'}</button>
        </form>
        {error && <p className="admin-err">{error}</p>}
        <button className="admin-demo-link" onClick={showDemo}>Voir un aperçu (données fictives)</button>
        <a className="admin-back" href="#/accueil">← Retour à l’app</a>
      </div>
    )
  }

  const totalDev = Math.max(1, Object.values(data.byDevice).reduce((s, n) => s + n, 0))
  const maxDay = Math.max(1, ...data.last7.map((d) => d.hits))
  const fmt = (n: number) => n.toLocaleString('fr-FR')

  return (
    <div className="admin">
      <header className="admin-head">
        <div>
          <h1>Tableau de bord</h1>
          <p className="admin-sub">Depuis le {new Date(data.since).toLocaleDateString('fr-FR', { day: 'numeric', month: 'long', year: 'numeric' })}{demo && ' · aperçu fictif'}</p>
        </div>
        <button className="admin-logout" onClick={logout} aria-label="Se déconnecter">⎋</button>
      </header>

      <div className="kpi-grid">
        <div className="kpi"><strong>{fmt(data.totalHits)}</strong><span>Connexions</span></div>
        <div className="kpi"><strong>{fmt(data.uniqueVisitors)}</strong><span>Visiteurs uniques</span></div>
        <div className="kpi accent"><strong>{fmt(data.activeToday)}</strong><span>Actifs aujourd’hui</span></div>
        <div className="kpi"><strong>{fmt(data.hitsToday)}</strong><span>Connexions aujourd’hui</span></div>
      </div>

      <section className="admin-card">
        <h2>Dans le monde</h2>
        <Globe points={data.points} />
        <p className="admin-note">{data.points.length} points — localisation approximative (ville), l’adresse IP n’est jamais stockée.</p>
      </section>

      <section className="admin-card">
        <h2>7 derniers jours</h2>
        <div className="daybars">
          {data.last7.map((d) => (
            <div key={d.day} className="daybar" title={`${d.hits} connexions`}>
              <span className="daybar-fill" style={{ height: `${(d.hits / maxDay) * 100}%` }} />
              <small>{new Date(d.day).toLocaleDateString('fr-FR', { weekday: 'narrow' })}</small>
            </div>
          ))}
        </div>
      </section>

      <section className="admin-card">
        <h2>Appareils</h2>
        <div className="dev-bars">
          {(['web', 'android', 'ios'] as const).map((k) => {
            const n = data.byDevice[k] ?? 0
            return (
              <div key={k} className="dev-row">
                <span className="dev-name">{DEVICE_LABEL[k]}</span>
                <span className="dev-track"><span className={`dev-fill ${k}`} style={{ width: `${(n / totalDev) * 100}%` }} /></span>
                <span className="dev-val">{fmt(n)} · {Math.round((n / totalDev) * 100)}%</span>
              </div>
            )
          })}
        </div>
      </section>

      <div className="admin-two">
        <section className="admin-card">
          <h2>Pays</h2>
          <ul className="geo-list">
            {data.topCountries.map((c) => (
              <li key={c.code}><span className="geo-flag">{flag(c.code)}</span><span className="grow">{COUNTRY[c.code] ?? c.code}</span><strong>{fmt(c.n)}</strong></li>
            ))}
            {data.topCountries.length === 0 && <li className="geo-empty">Aucune donnée de localisation pour l’instant.</li>}
          </ul>
        </section>
        <section className="admin-card">
          <h2>Villes</h2>
          <ul className="geo-list">
            {data.topCities.map((c, i) => (
              <li key={i}><span className="geo-flag">{flag(c.country)}</span><span className="grow">{c.city}</span><strong>{fmt(c.n)}</strong></li>
            ))}
            {data.topCities.length === 0 && <li className="geo-empty">Aucune donnée de localisation pour l’instant.</li>}
          </ul>
        </section>
      </div>

      <a className="admin-back" href="#/accueil">← Retour à l’app</a>
    </div>
  )
}
