import { useLocalStorage } from '../hooks/useLocalStorage'

/** Notes déjà ouvertes (pour ne plus mettre la dernière en couleur d'accent une fois vue). */
export function useSeenGrades() {
  const [seen, setSeen] = useLocalStorage<string[]>('edo:seen-grades', [])
  return { isSeen: (id: string) => seen.includes(id), markSeen: (id: string) => { if (!seen.includes(id)) setSeen([...seen, id].slice(-500)) } }
}
