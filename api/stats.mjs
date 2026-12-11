// Vercel : statistiques d'usage. Sans disque persistant, les stats vivent dans /tmp.
process.env.DATA_DIR ||= '/tmp/edo-data'
const { statsApi } = await import('../server/stats.mjs')
const api = statsApi('/api')

export default function handler(req, res) {
  const u = new URL(req.url, 'http://x')
  const p = u.searchParams.get('p') ?? ''
  u.searchParams.delete('p')
  req.url = `/api/${p}${u.search}`
  return api(req, res, () => { res.statusCode = 404; res.end('Introuvable') })
}
