import { useMemo, useState, type FormEvent } from 'react'
import { Sheet } from './Sheet'
import { Icon } from './Icon'
import { useData, useSession } from '../state/session'
import { toast } from '../fx'

const iso = (d: Date) => `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`

/** Petit bouton « + » rond, à côté d'un titre. */
export function PlusButton({ onClick, label }: { onClick: () => void; label: string }) {
  return <button type="button" className="plus-btn" onClick={onClick} aria-label={label}><Icon name="plus" size={16} /></button>
}

/** Ajout d'un devoir ou d'un contrôle qui n'est pas sur École Directe (gardé sur l'appareil). */
export function AddHomeworkSheet({ open, onClose, test: initialTest }: { open: boolean; onClose: () => void; test: boolean }) {
  const { grades, homework } = useData()
  const { addHomework } = useSession()
  const subjects = useMemo(() => [...new Set([...grades.map((g) => g.subject), ...homework.map((h) => h.subject)])].sort((a, b) => a.localeCompare(b, 'fr')), [grades, homework])
  const tomorrow = new Date(); tomorrow.setDate(tomorrow.getDate() + 1)
  const [subject, setSubject] = useState('')
  const [due, setDue] = useState(iso(tomorrow))
  const [title, setTitle] = useState('')
  const [test, setTest] = useState(initialTest)
  const [key, setKey] = useState(0)
  const ok = subject.trim() && due

  const reset = () => { setSubject(''); setDue(iso(tomorrow)); setTitle(''); setTest(initialTest); setKey((k) => k + 1) }
  const close = () => { onClose(); setTimeout(reset, 400) }
  const save = (e: FormEvent) => {
    e.preventDefault()
    if (!ok) return
    addHomework({ subject: subject.trim(), due, title: title.trim() || (test ? 'Contrôle' : 'Devoir'), test })
    toast(test ? 'Contrôle ajouté' : 'Devoir ajouté')
    close()
  }

  return (
    <Sheet open={open} title={initialTest ? 'Ajouter un contrôle' : 'Ajouter un devoir'} onClose={close}>
      <h2 className="sheet-title">{initialTest ? 'Ajouter un contrôle' : 'Ajouter un devoir'}</h2>
      <form className="sheet-form" onSubmit={save} key={key}>
        <label className="field"><span>Matière</span>
          <input list="add-hw-subjects" value={subject} onChange={(e) => setSubject(e.target.value)} placeholder="Choisir ou écrire" maxLength={40} required />
          <datalist id="add-hw-subjects">{subjects.map((s) => <option key={s} value={s} />)}</datalist>
        </label>
        <label className="field"><span>Date</span><input type="date" value={due} min={iso(new Date())} onChange={(e) => setDue(e.target.value)} required /></label>
        <label className="field"><span>{test ? 'Sur quoi il porte' : 'Consigne'}</span>
          <textarea rows={3} value={title} onChange={(e) => setTitle(e.target.value)} maxLength={300} placeholder={test ? 'Ex. : chapitre 4, les fonctions affines' : 'Ex. : exercices 3 à 5 p. 112'} />
        </label>
        {!initialTest && (
          <label className="toggle-row hw-done">
            <span className="grow"><span>C’est un contrôle</span></span>
            <input type="checkbox" role="switch" className="switch" checked={test} onChange={(e) => setTest(e.target.checked)} />
          </label>
        )}
        <button className="btn primary" disabled={!ok}>Ajouter</button>
      </form>
    </Sheet>
  )
}
