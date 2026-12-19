import { lazy, type ComponentType, type LazyExoticComponent } from 'react'

export interface AppDef { id: string; name: string; title: string; C: LazyExoticComponent<ComponentType> }

export const APPS: AppDef[] = [
  { id: 'calculs', name: 'Calculs', title: 'CALCULS', C: lazy(() => import('./Calculs')) },
  { id: 'grapheur', name: 'Grapheur', title: 'GRAPHEUR', C: lazy(() => import('./Grapheur')) },
  { id: 'python', name: 'Python', title: 'PYTHON', C: lazy(() => import('./Python')) },
  { id: 'statistiques', name: 'Statistiques', title: 'STATISTIQUES', C: lazy(() => import('./Statistiques')) },
  { id: 'probabilites', name: 'Probabilités', title: 'PROBABILITÉS', C: lazy(() => import('./Probabilites')) },
  { id: 'inference', name: 'Inférence', title: 'INFÉRENCE', C: lazy(() => import('./Inference')) },
  { id: 'equations', name: 'Équations', title: 'ÉQUATIONS', C: lazy(() => import('./Equations')) },
  { id: 'suites', name: 'Suites', title: 'SUITES', C: lazy(() => import('./Suites')) },
  { id: 'regressions', name: 'Régressions', title: 'RÉGRESSIONS', C: lazy(() => import('./Regressions')) },
  { id: 'elements', name: 'Éléments', title: 'ÉLÉMENTS', C: lazy(() => import('./Elements')) },
  { id: 'finance', name: 'Finance', title: 'FINANCE', C: lazy(() => import('./Finance')) },
  { id: 'parametres', name: 'Paramètres', title: 'PARAMÈTRES', C: lazy(() => import('./Parametres')) },
]
