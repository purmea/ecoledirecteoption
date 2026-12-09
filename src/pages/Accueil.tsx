import { useData, useSession } from '../state/session'
import { reauthUi, useReauthUi } from '../state/reauthUi'
import { Icon } from '../components/Icon'
import { averageTimeline, fmt, formatDate, generalAverage, greeting } from '../lib'
import { Empty, SectionTitle } from '../components/ui'
import { Sparkline } from '../components/charts'
import { Avatar, useMyProfile } from '../profile/useMyProfile'
import { displayedMonday, isoDate } from '../api/ecoledirecte'
import { NowCard } from '../components/NowCard'
import { CountUp } from '../fx'
import { useLocalStorage } from '../hooks/useLocalStorage'
import { useState, useEffect, useCallback } from 'react'
import { Sheet } from '../components/Sheet'
import { AddHomeworkSheet, PlusButton } from '../components/AddHomework'
import { GradeDetail } from './Notes'
import type { Grade } from '../types'
import { useTests } from '../state/tests'
import { useSeenGrades } from '../state/seen'
import type { ReactNode } from 'react'

/** Section repliable de l'accueil : titre + chevron ; l'état ouvert/fermé est gardé même après fermeture de l'app. */
function Fold({ id, title, meta, badge = 0, onOpen, children }: { id: string; title: ReactNode; meta?: ReactNode; badge?: number; onOpen?: () => void; children: ReactNode }) {
  const [open, setOpen] = useLocalStorage<boolean>(`edo:fold:${id}`, false)
  useEffect(() => { if (open && badge > 0) onOpen?.() }, [open, badge, onOpen])
  return (
    <section className={`fold ${open ? 'open' : ''}`}>
      <div className="fold-head">
        <button className="fold-btn" onClick={() => setOpen(!open)} aria-expanded={open}>
          <h2>{title}</h2>
          {badge > 0 && !open && <span className="fold-badge">{badge}</span>}
          <svg className="fold-chev" viewBox="0 0 24 24" width="18" height="18" aria-hidden="true"><path d="M9 6l6 6-6 6" /></svg>
        </button>
        {meta}
      </div>
      <div className="fold-body"><div>{children}</div></div>
    </section>
  )
}

const KIND = { absence: 'Absence', retard: 'Retard', punition: 'Punition', sanction: 'Sanction', exclusion: 'Exclusion' } as const

export function Accueil() {
  const { student, grades, lessons, homework, currentPeriod, incidents = [] } = useData()
  const { mode, applyPlan, expired } = useSession()
  const reauth = useReauthUi()
  const me = useMyProfile()
  const tests = useTests()
  const seen = useSeenGrades()
  const [adding, setAdding] = useState(false)
  const [seenVie, setSeenVie] = useLocalStorage<string[] | null>('edo:seen-vie', null)
  const vieIds = incidents.map((i) => String(i.id))
  useEffect(() => { if (seenVie === null && incidents.length) setSeenVie(vieIds) }, [seenVie, incidents.length]) // 1re visite : rien de "nouveau"
  const vieNew = seenVie ? vieIds.filter((x) => !seenVie.includes(x)).length : 0
  const markVie = useCallback(() => setSeenVie(vieIds), [vieIds.join()])
  const todayIso = new Date().toISOString().slice(0, 10)
  const upcomingTests = homework.filter((h) => h.due.slice(0, 10) >= todayIso && !h.done && tests.isTest(h))
    .sort((a, b) => a.due.localeCompare(b.due))
  const daysLeft = (d: string) => Math.round((+new Date(d.slice(0, 10) + 'T12:00') - +new Date(todayIso + 'T12:00')) / 864e5)
  const [openGrade, setOpenGrade] = useState<Grade | null>(null)
  const periodGrades = grades.filter((g) => g.period === currentPeriod)
  const avg = generalAverage(periodGrades)
  // Graphique de l'accueil : toute l'année
  const trend = averageTimeline(grades)
  const delta = trend.length > 1 ? trend[trend.length - 1].value - trend[trend.length - 2].value : null
  const latest = [...grades].sort((a, b) => b.date.localeCompare(a.date)).slice(0, 3)


  return (
    <div className="home-fit">
      <header className="page-header home-head">
        <div>
          <p className="eyebrow">
            {new Date().toLocaleDateString('fr-FR', { weekday: 'long', day: 'numeric', month: 'long' })}
            {mode === 'demo' && <span className="tag">Démo</span>}
          </p>
          <h1>{greeting()} {student.firstName}</h1>
        </div>
        {expired && reauth.dismissed && (
          <button className="reauth-dot" onClick={() => reauthUi.set({ open: true })} aria-label="Session expirée : se reconnecter">
            <Icon name="key" size={18} />
          </button>
        )}
        <a href="#/profil" aria-label="Mon profil"><Avatar profile={me} initials={`${student.firstName[0]}${student.lastName[0] ?? ''}`} size={44} /></a>
      </header>

      <a href="#/notes" className="hero">
        <div>
          <span className="eyebrow">Moyenne générale</span>
          <strong className="big">{avg !== null ? <CountUp value={avg} /> : '—'}<small>/20</small></strong>
          {delta !== null && Math.abs(delta) >= 0.01 && (
            <span className="delta">
              {delta > 0 ? '+' : '−'}{fmt(Math.abs(delta))} depuis la dernière note
            </span>
          )}
        </div>
        <Sparkline points={trend} />
      </a>

      <NowCard lessons={applyPlan(lessons, isoDate(displayedMonday()))} />

      <SectionTitle>Dernières notes</SectionTitle>
      {latest.length === 0 ? <Empty>Aucune note</Empty> : (
        <div className="notes-row">
          {latest.map((g) => (
            <button key={g.id} onClick={() => { setOpenGrade(g); seen.markSeen(g.id) }} className={`note-tile ${g === latest[0] && !seen.isSeen(g.id) ? 'latest' : ''}`} aria-label={`${g.subject} : ${fmt(g.value)} sur ${g.outOf}`}>
              <strong>{fmt(g.value)}<small>/{g.outOf}</small></strong>
              <span className="note-subject">{g.subject}</span>
              <small>{formatDate(g.date)}</small>
            </button>
          ))}
        </div>
      )}

      <SectionTitle meta={<PlusButton onClick={() => setAdding(true)} label="Ajouter un contrôle" />}>Contrôles à venir</SectionTitle>
      <AddHomeworkSheet open={adding} onClose={() => setAdding(false)} test />
      {upcomingTests.length === 0 ? <Empty>Aucun contrôle prévu</Empty> : (
        <ul className="list tests">
          {upcomingTests.slice(0, 4).map((h) => {
            const n = daysLeft(h.due)
            return (
              <li key={h.id}>
                <a href={`#/devoirs/${h.id}`} className="test-line">
                  <strong className="grow">{h.subject}</strong>
                  <span className="days-left">{n === 0 ? 'Aujourd’hui' : n === 1 ? 'Demain' : `J-${n}`}</span>
                </a>
              </li>
            )
          })}
        </ul>
      )}

      <div className="home-folds">

      {incidents.length > 0 && (
        <Fold id="vie" title="Vie scolaire" badge={vieNew} onOpen={markVie}>
          <ul className="list">
            {incidents.slice(0, 6).map((i) => (
              <li key={i.id}>
                <div className="grow">
                  <strong>{KIND[i.kind]}{(i.kind === 'absence' || i.kind === 'retard') && (
                    <span className={`status ${i.justified ? '' : 'bad'}`}>{i.justified ? 'Justifiée' : 'Non justifiée'}</span>
                  )}</strong>
                  <small className="clamp">{[i.label, i.detail].filter(Boolean).join(' · ') || '—'}</small>
                </div>
                <span className="muted small nowrap">{formatDate(i.date, { day: 'numeric', month: 'short' })}</span>
              </li>
            ))}
          </ul>
        </Fold>
      )}
      </div>
      <Sheet open={!!openGrade} title="Détail de la note" onClose={() => setOpenGrade(null)}>
        {openGrade && <GradeDetail g={openGrade} all={periodGrades} />}
      </Sheet>
    </div>
  )
}
