import { useLocalStorage } from '../hooks/useLocalStorage'
import type { Homework } from '../types'

/** Mots qui trahissent un contrôle même quand le prof n'a pas coché « évaluation ». */
const TEST_WORDS = /\b(contr[ôo]le|[ée]valuation|[ée]val|interro(gation)?|ds|devoir surveill[ée]|test|qcm|examen|bac blanc|brevet blanc|partiel)\b/i

/** Contrôles : coche de l'école, mots-clés, ou choix manuel (qui a toujours le dernier mot). */
export function useTests() {
  const [marks, setMarks] = useLocalStorage<Record<string, boolean>>('edo:tests', {})
  const isTest = (h: Homework) => marks[h.id] ?? (!!h.test || TEST_WORDS.test(h.title))
  const guessed = (h: Homework) => marks[h.id] === undefined && !h.test && TEST_WORDS.test(h.title)
  const setTest = (h: Homework, v: boolean) => setMarks({ ...marks, [h.id]: v })
  return { isTest, guessed, setTest }
}
