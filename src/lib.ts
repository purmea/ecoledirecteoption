import type { Grade } from './types'

/** Note ramenée sur 20. */
export const on20 = (g: Grade) => (g.value / g.outOf) * 20

export function weightedAverage(list: Grade[]): number | null {
  const totalCoef = list.reduce((s, g) => s + g.coef, 0)
  if (!totalCoef) return null
  return list.reduce((s, g) => s + on20(g) * g.coef, 0) / totalCoef
}

/** Moyenne générale = moyenne des moyennes par matière (comme sur École Directe, coef matière = 1). */
export function generalAverage(list: Grade[]): number | null {
  const subjects = groupBySubject(list)
  if (!subjects.length) return null
  // Pondérée par le coefficient de chaque matière (1 si l'établissement n'en donne pas)
  const total = subjects.reduce((s, x) => s + x.coef, 0)
  return subjects.reduce((s, x) => s + x.average * x.coef, 0) / total
}

export function groupBySubject(list: Grade[]) {
  const map = new Map<string, Grade[]>()
  for (const g of list) map.set(g.subject, [...(map.get(g.subject) ?? []), g])
  return [...map.entries()].map(([subject, items]) => {
    const withClass = items.filter((g) => g.classAvg !== null)
    const classTotal = withClass.reduce((s, g) => s + g.coef, 0)
    return {
      subject,
      coef: items.find((g) => g.subjectCoef)?.subjectCoef ?? 1,
      hasCoef: items.some((g) => g.subjectCoef),
      items: [...items].sort((a, b) => b.date.localeCompare(a.date)),
      average: weightedAverage(items)!,
      /** Évolution de la moyenne de la matière avec la dernière note (null s'il n'y a qu'une note). */
      delta: items.length > 1 ? weightedAverage(items)! - weightedAverage([...items].sort((a, b) => b.date.localeCompare(a.date)).slice(1))! : null,
      classAverage: classTotal
        ? withClass.reduce((s, g) => s + ((g.classAvg! / g.outOf) * 20) * g.coef, 0) / classTotal
        : null,
    }
  })
}

/** Évolution de la moyenne générale : un point par date de note. */
export function averageTimeline(list: Grade[]) {
  const sorted = [...list].sort((a, b) => a.date.localeCompare(b.date))
  const dates = [...new Set(sorted.map((g) => g.date))]
  return dates.map((date) => ({ date, value: generalAverage(sorted.filter((g) => g.date <= date))! }))
}

export const fmt = (n: number) => n.toLocaleString('fr-FR', { maximumFractionDigits: 2 })

export const formatDate = (iso: string, opts: Intl.DateTimeFormatOptions = { day: 'numeric', month: 'short' }) =>
  new Date(iso + 'T12:00:00').toLocaleDateString('fr-FR', opts)

export const DAYS = ['Lundi', 'Mardi', 'Mercredi', 'Jeudi', 'Vendredi']

/** Index du jour scolaire courant (0 = lundi), week-end → lundi. */
export function todayIndex(d = new Date()) {
  const i = (d.getDay() + 6) % 7
  return i > 4 ? 0 : i
}

export function greeting(d = new Date()) {
  const h = d.getHours()
  return h < 5 || h >= 18 ? 'Bonsoir' : 'Bonjour'
}

/** « à l'instant », « il y a 5 min », « il y a 2 h », « hier »… */
export function timeAgo(at: number, now = Date.now()) {
  const min = Math.floor((now - at) / 60000)
  if (min < 1) return 'à l’instant'
  if (min < 60) return `il y a ${min} min`
  const h = Math.floor(min / 60)
  if (h < 24) return `il y a ${h} h`
  const d = Math.floor(h / 24)
  return d === 1 ? 'hier' : `il y a ${d} jours`
}

/** « 1er Trimestre » → « T1 », « 2ème Semestre » → « S2 » ; autre libellé : inchangé (écoles à périodes différentes). */
/** Période « principale » (Trimestre 2, 1er semestre…) — le reste (mi-semestre, bac blanc…) va dans la rangée secondaire. */
export const isMainPeriod = (label: string) => /^\s*(\d+\s*(er|re|e|ème|eme|ère)?\s*)?(trimestre|semestre)(\s*\d+)?\s*$/i.test(label)
/** Raccourcit sans couper : « Bac blanc semestre 2 » → « Bac blanc S2 ». */
export const periodChip = (label: string) => label
  .replace(/(\d+)\s*(?:er|re|e|ème|eme|ère)?\s*(trimestre|semestre)/gi, (_, n, w) => `${w[0].toUpperCase()}${n}`)
  .replace(/(trimestre|semestre)\s*(\d+)/gi, (_, w, n) => `${w[0].toUpperCase()}${n}`)
  .replace(/\s+/g, ' ').trim()
export function periodShort(label: string) {
  const a = /(\d+)\s*(?:er|re|e|ème|eme|ère)?\s*(trimestre|semestre)/i.exec(label)
  if (a) return `${a[2][0].toUpperCase()}${a[1]}`
  const b = /(trimestre|semestre)\s*(\d+)/i.exec(label)
  if (b) return `${b[1][0].toUpperCase()}${b[2]}`
  return label
}

/** Devoirs encore à faire pour DEMAIN uniquement (0 = pas de pastille), quels que soient ceux des autres jours. */
/** Devoirs restants pour le prochain jour de cours qui a des devoirs (demain, ou lundi le vendredi…). */
export function homeworkForTomorrow(homework: { due: string; done: boolean }[], now = new Date()) {
  const today = `${now.getFullYear()}-${String(now.getMonth() + 1).padStart(2, '0')}-${String(now.getDate()).padStart(2, '0')}`
  const next = homework.filter((h) => h.due > today && !h.done).map((h) => h.due).sort()[0]
  return next ? homework.filter((h) => !h.done && h.due === next).length : 0
}

/** Série en cours : nombre de dernières notes d'affilée qui ont fait monter la moyenne générale (une note qui la fait baisser remet à 0). */
export function gradeStreak(list: Grade[]) {
  const sorted = [...list].sort((a, b) => a.date.localeCompare(b.date) || a.id.localeCompare(b.id))
  let streak = 0
  let prev: number | null = null
  for (let i = 0; i < sorted.length; i++) {
    const avg = generalAverage(sorted.slice(0, i + 1))
    if (prev !== null && avg !== null) {
      if (avg > prev + 1e-9) streak++
      else if (avg < prev - 1e-9) streak = 0
    }
    prev = avg
  }
  return streak
}
