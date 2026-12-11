// Mesure d'usage côté app : on envoie UNIQUEMENT le type d'appareil.
// Aucune donnée perso (identifiant, mot de passe, nom, notes) n'est transmise.
// Le serveur ajoute une localisation approximative (pays/ville) ; l'IP n'est jamais stockée.
import { API_BASE } from './api/client'

type Platform = 'web' | 'android' | 'ios'

/** Appareil courant : natif (Capacitor) ou navigateur. */
export function platform(): Platform {
  const cap = (globalThis as { Capacitor?: { getPlatform?: () => string } }).Capacitor
  const p = cap?.getPlatform?.()
  if (p === 'android' || p === 'ios') return p
  return 'web'
}

let sent = false

function hit() {
  try {
    const body = JSON.stringify({ device: platform() })
    // keepalive : l'envoi aboutit même si la page se ferme juste après.
    void fetch(`${API_BASE}/stats/hit`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body,
      keepalive: true,
    }).catch(() => { /* mesure best-effort : on n'ennuie jamais l'utilisateur */ })
  } catch { /* ignoré */ }
}

/** Une connexion par ouverture d'app (dédupliquée pour cette session de page). */
export function trackOpen() {
  if (sent) return
  sent = true
  hit()
}
