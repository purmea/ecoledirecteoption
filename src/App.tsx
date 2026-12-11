import { useEffect, useRef, useState } from 'react'
import { useHashRoute } from './hooks/useHashRoute'
import { useAppearance } from './state/appearance'
import { SessionProvider, useMessages, useSession } from './state/session'
import { BottomNav } from './components/BottomNav'
import { Reauth } from './components/Reauth'
import { Confetti, Toaster, toast } from './fx'
import { homeworkForTomorrow } from './lib'
import { Skeleton } from './components/Skeleton'
import { usePullToRefresh } from './hooks/usePullToRefresh'
import { Accueil } from './pages/Accueil'
import { Notes } from './pages/Notes'
import { Planning } from './pages/Planning'
import { DevoirView, Devoirs } from './pages/Devoirs'
import { Login } from './pages/Login'
import { MessageView, Messages } from './pages/Messages'
import { Profil } from './pages/Profil'
import { Reglages } from './pages/Reglages'
import { Admin } from './pages/Admin'
import { AppearanceProvider } from './state/appearance'

export default function App() {
  return (
    <AppearanceProvider>
      <SessionProvider>
        <Shell />
      </SessionProvider>
    </AppearanceProvider>
  )
}

function Shell() {
  const { status, data, error, mode, refresh } = useSession()
  const { route, param } = useHashRoute()
  // Barre de l'heure / batterie (iPhone) : couleur du fond du thème, toujours blanche dans l'emploi du temps
  const { colors } = useAppearance()
  useEffect(() => {
    const id = requestAnimationFrame(() => {
      const bg = route === 'planning' ? '#ffffff' : getComputedStyle(document.body).backgroundColor
      document.querySelectorAll('meta[name="theme-color"]').forEach((m) => m.setAttribute('content', bg))
      document.documentElement.style.colorScheme = route === 'planning' ? 'light' : colors.dark ? 'dark' : 'light'
    })
    return () => cancelAnimationFrame(id)
  }, [route, colors])
  const messages = useMessages()
  const order = ['accueil', 'notes', 'planning', 'devoirs', 'messages', 'profil', 'reglages']
  const idx = Math.max(0, order.indexOf(route))
  const prevIdx = useRef(idx)
  const dir = idx === prevIdx.current ? 0 : idx > prevIdx.current ? 1 : -1
  useEffect(() => { prevIdx.current = idx }, [idx])

  // Barre de titre compacte (façon iOS) : apparaît quand le grand titre a défilé hors de l'écran.
  // Animation d'entrée seulement quand on change d'onglet, pas en ouvrant/fermant un détail
  const nav = useRef({ route, param, still: false })
  if (nav.current.route !== route) nav.current = { route, param, still: false }
  else if (nav.current.param !== param) nav.current = { route, param, still: true }
  const still = nav.current.still
  const [scrolled, setScrolled] = useState(false)
  useEffect(() => {
    const on = () => setScrolled(window.scrollY > 64)
    on()
    window.addEventListener('scroll', on, { passive: true })
    return () => window.removeEventListener('scroll', on)
  }, [])
  const titles: Record<string, string> = { accueil: 'Accueil', notes: 'Notes', planning: 'Emploi du temps', devoirs: 'Devoirs', messages: 'Messages', profil: 'Réglages', reglages: 'Réglages' }

  const ptr = usePullToRefresh(async () => { await refresh(); toast('Données à jour') }, mode === 'live' && status === 'ready')

  // Tableau de bord admin : surface à part, accessible sans compte École Directe (clé admin).
  if (route === 'admin') return <main className="page admin-page"><Admin /></main>
  if (status === 'signed-out') return <Login />
  if (status === 'loading' || !data) return <Skeleton />

  const todo = homeworkForTomorrow(data.homework)
  const unread = messages.filter((m) => !m.read && !m.archived).length
  return (
    <div className="app">
      <div className={`ptr ${ptr.busy ? 'busy' : ''} ${ptr.ready ? 'ready' : ''}`} style={{ transform: `translateY(${ptr.pull - 44}px)`, opacity: Math.min(1, ptr.pull / 50) }} aria-hidden="true">
        <span className="ptr-spin" style={{ transform: ptr.busy ? undefined : `rotate(${ptr.pull * 5}deg)` }} />
      </div>
      <div className={`topbar ${scrolled && route !== 'accueil' ? 'on' : ''}`} aria-hidden="true"><span>{titles[route]}</span></div>
      {route === 'planning' ? <Planning /> : (
      <main className={`page ${still ? 'still' : ''}`} key={route} data-dir={dir}
        style={ptr.pull > 0 ? { transform: `translateY(${ptr.pull * 0.35}px)` } : undefined}>
        {error && <p className="banner" role="alert">{error}</p>}
        {route === 'accueil' && <Accueil />}
        {route === 'notes' && <Notes />}
        {route === 'devoirs' && (param ? <DevoirView id={param} key={param} /> : <Devoirs />)}
        {route === 'messages' && (param ? <MessageView id={param} key={param} /> : <Messages />)}
        {route === 'profil' && <Profil />}
        {route === 'reglages' && <Reglages />}
      </main>
      )}
      {route !== 'planning' && <BottomNav current={route} badges={{ devoirs: todo, messages: unread }} />}
      <Reauth />
      <Toaster />
      <Confetti />
    </div>
  )
}
