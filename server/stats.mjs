// Statistiques d'usage — anonymes et sans donnée sensible.
//
// Ce que ça garde : nombre de connexions, type d'appareil (web / Android / iOS),
// et une localisation APPROXIMATIVE (pays, ville, lat/lon arrondies à ~10 km)
// fournie par l'hébergeur (en-têtes de géoloc de Vercel) — jamais l'adresse IP brute,
// jamais l'identifiant, le mot de passe, le nom de l'élève, les notes ou les messages.
//
// Un visiteur est compté via une empreinte non réversible (hachage salé de l'IP + navigateur) ;
// l'IP elle-même n'est jamais écrite sur le disque.
//
// Stockage : data/stats.json (ou $DATA_DIR/stats.json), même principe que les profils.

import { createHash, randomBytes } from 'node:crypto'
import { mkdir, readFile, rename, writeFile } from 'node:fs/promises'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const DATA_DIR = process.env.DATA_DIR || fileURLToPath(new URL('../data/', import.meta.url))
const DATA_FILE = join(DATA_DIR, 'stats.json')
const MAX_VISITORS = 8000
const MAX_POINTS = 800

const empty = () => ({
  salt: randomBytes(16).toString('hex'),
  since: new Date().toISOString(),
  totalHits: 0,
  byDevice: { web: 0, android: 0, ios: 0 },
  byCountry: {},
  byCity: {},
  byDay: {},
  visitors: {},
  points: [],
})

let db = empty()
let loaded = null
let writing = Promise.resolve()

function load() {
  loaded ??= readFile(DATA_FILE, 'utf8')
    .then((t) => { db = { ...empty(), ...JSON.parse(t) } })
    .catch(() => {})
  return loaded
}

function persist() {
  const snapshot = JSON.stringify(db)
  writing = writing.then(async () => {
    await mkdir(dirname(DATA_FILE), { recursive: true })
    const tmp = DATA_FILE + '.tmp'
    await writeFile(tmp, snapshot)
    await rename(tmp, DATA_FILE)
  }).catch((e) => console.error('[stats] écriture impossible :', e))
  return writing
}

const DEVICES = new Set(['web', 'android', 'ios'])
const today = () => new Date().toISOString().slice(0, 10)

/** Première IP de la chaîne x-forwarded-for, sinon l'adresse de la socket. */
function clientIp(req) {
  const fwd = String(req.headers['x-forwarded-for'] ?? '').split(',')[0].trim()
  return fwd || req.socket?.remoteAddress || ''
}

/** Géoloc approximative posée par l'hébergeur (Vercel). Absente en local → point ignoré. */
function geo(req) {
  const h = req.headers
  const dec = (v) => { try { return decodeURIComponent(String(v)) } catch { return String(v ?? '') } }
  const country = String(h['x-vercel-ip-country'] ?? '').toUpperCase().slice(0, 2)
  const city = dec(h['x-vercel-ip-city'] ?? '').slice(0, 60)
  const latRaw = Number(h['x-vercel-ip-latitude'])
  const lonRaw = Number(h['x-vercel-ip-longitude'])
  const round = (n) => Math.round(n * 10) / 10 // ~11 km : on ne localise pas une rue
  const lat = Number.isFinite(latRaw) ? round(latRaw) : null
  const lon = Number.isFinite(lonRaw) ? round(lonRaw) : null
  return { country, city, lat, lon }
}

/** Enregistre une connexion. `info` ne vient QUE de l'appareil : appareil + événement. */
export async function record(req, info = {}) {
  await load()
  const device = DEVICES.has(info.device) ? info.device : 'web'
  const g = geo(req)
  const ip = clientIp(req)
  const ua = String(req.headers['user-agent'] ?? '').slice(0, 200)
  // Empreinte non réversible ; l'IP n'est jamais stockée.
  const hash = createHash('sha256').update(`${ip}|${ua}|${db.salt}`).digest('hex').slice(0, 12)
  const day = today()
  const now = Date.now()

  db.totalHits++
  db.byDevice[device] = (db.byDevice[device] ?? 0) + 1
  db.byDay[day] = (db.byDay[day] ?? 0) + 1
  if (g.country) db.byCountry[g.country] = (db.byCountry[g.country] ?? 0) + 1
  if (g.country && g.city) { const k = `${g.country}|${g.city}`; db.byCity[k] = (db.byCity[k] ?? 0) + 1 }

  const v = db.visitors[hash]
  if (v) { v.last = now; v.hits++; v.device = device; if (g.country) v.country = g.country; if (g.city) v.city = g.city; if (g.lat != null) { v.lat = g.lat; v.lon = g.lon } }
  else db.visitors[hash] = { first: now, last: now, hits: 1, device, country: g.country || null, city: g.city || null, lat: g.lat, lon: g.lon }

  // Point pour le globe (localisation grossière uniquement).
  if (g.lat != null && g.lon != null) {
    db.points.push({ lat: g.lat, lon: g.lon, city: g.city || null, country: g.country || null, device, at: now })
    if (db.points.length > MAX_POINTS) db.points = db.points.slice(-MAX_POINTS)
  }

  // Plafond : on garde les visiteurs les plus récents.
  const keys = Object.keys(db.visitors)
  if (keys.length > MAX_VISITORS) {
    keys.sort((a, b) => db.visitors[a].last - db.visitors[b].last)
    for (const k of keys.slice(0, keys.length - MAX_VISITORS)) delete db.visitors[k]
  }
  await persist()
}

/** Agrégats pour la page admin. Aucune donnée permettant d'identifier quelqu'un. */
export async function summary() {
  await load()
  const day = today()
  const visitors = Object.values(db.visitors)
  const activeToday = visitors.filter((v) => new Date(v.last).toISOString().slice(0, 10) === day).length
  const last7 = [...Array(7)].map((_, i) => {
    const d = new Date(); d.setDate(d.getDate() - (6 - i)); const k = d.toISOString().slice(0, 10)
    return { day: k, hits: db.byDay[k] ?? 0 }
  })
  const top = (obj, n) => Object.entries(obj).sort((a, b) => b[1] - a[1]).slice(0, n)
  return {
    since: db.since,
    totalHits: db.totalHits,
    uniqueVisitors: visitors.length,
    activeToday,
    hitsToday: db.byDay[day] ?? 0,
    byDevice: db.byDevice,
    topCountries: top(db.byCountry, 12).map(([code, n]) => ({ code, n })),
    topCities: top(db.byCity, 12).map(([k, n]) => { const [country, ...c] = k.split('|'); return { country, city: c.join('|'), n } }),
    last7,
    points: db.points.map((p) => ({ lat: p.lat, lon: p.lon, city: p.city, country: p.country, device: p.device, at: p.at })),
  }
}

// --- HTTP -------------------------------------------------------------------

function send(res, status, body) {
  res.statusCode = status
  res.setHeader('Content-Type', 'application/json; charset=utf-8')
  res.setHeader('Cache-Control', 'no-store')
  // L'app native appelle depuis une autre origine : on autorise la lecture.
  res.setHeader('Access-Control-Allow-Origin', '*')
  res.setHeader('Access-Control-Allow-Headers', 'Content-Type, X-Admin-Key')
  res.end(JSON.stringify(body))
}

function readJson(req) {
  return new Promise((resolve) => {
    let size = 0; const chunks = []
    req.on('data', (c) => { size += c.length; if (size > 4096) req.destroy(); else chunks.push(c) })
    req.on('end', () => { try { resolve(JSON.parse(Buffer.concat(chunks).toString('utf8') || '{}')) } catch { resolve({}) } })
    req.on('error', () => resolve({}))
  })
}

/**
 * Routes :
 *   POST /api/stats/hit       enregistre une connexion (corps : { device })
 *   GET  /api/stats/summary   agrégats (en-tête X-Admin-Key requis)
 */
export function statsApi(prefix = '/api') {
  return async (req, res, next) => {
    if (!req.url?.startsWith(prefix + '/stats')) return next()
    const path = new URL(req.url, 'http://x').pathname.slice(prefix.length)
    if (req.method === 'OPTIONS') return send(res, 204, {})
    try {
      if (req.method === 'POST' && path === '/stats/hit') {
        const body = await readJson(req)
        await record(req, { device: body.device })
        return send(res, 200, { ok: true })
      }
      if (req.method === 'GET' && path === '/stats/summary') {
        const key = process.env.ADMIN_KEY
        if (!key) return send(res, 503, { error: 'Admin non configuré (définis ADMIN_KEY sur le serveur).' })
        if (String(req.headers['x-admin-key'] ?? '') !== key) return send(res, 401, { error: 'Clé admin invalide' })
        return send(res, 200, await summary())
      }
      return send(res, 404, { error: 'Route inconnue' })
    } catch (e) {
      return send(res, 400, { error: e instanceof Error ? e.message : String(e) })
    }
  }
}
