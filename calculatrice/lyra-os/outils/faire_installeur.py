#!/usr/bin/env python3
"""Lyra : fabrique la page d'installation (un seul fichier HTML à ouvrir dans Chrome).

  python3 outils/faire_installeur.py <dossier des .dfu> <fichier de sortie .html> <version>

Le dossier doit contenir n0110/, n0115/ et n0120/ avec lyra.A.dfu et lyra.B.dfu.
La page parle à la calculatrice par WebUSB avec le protocole DFU standard (DfuSe) :
elle lit le modèle, repère l'emplacement libre (A ou B), y écrit Lyra puis la lance.
"""
import base64
import json
import os
import sys

dossier, sortie, version = sys.argv[1], sys.argv[2], sys.argv[3]
fichiers = {}
for modele in ('n0110', 'n0115', 'n0120'):
    for slot in ('A', 'B'):
        chemin = os.path.join(dossier, modele, 'lyra.%s.dfu' % slot)
        fichiers['%s.%s' % (modele, slot)] = base64.b64encode(open(chemin, 'rb').read()).decode()

PAGE = r'''<!DOCTYPE html>
<html lang="fr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Installer Lyra</title>
<style>
  :root { --acc: #f5b80b; --ink: #1b232c; --muted: #5d6875; --line: #e2e6ea; }
  * { box-sizing: border-box; }
  body { margin: 0; font: 16px/1.5 system-ui, -apple-system, "Segoe UI", sans-serif; color: var(--ink); background: #f6f7f9; }
  header { background: var(--acc); padding: 18px 24px; }
  header h1 { margin: 0; font-size: 22px; letter-spacing: .02em; }
  header p { margin: 2px 0 0; font-size: 14px; }
  main { max-width: 720px; margin: 0 auto; padding: 20px 24px 48px; }
  section { background: #fff; border: 1px solid var(--line); border-radius: 12px; padding: 18px 20px; margin: 16px 0; }
  h2 { font-size: 17px; margin: 0 0 8px; }
  ol { margin: 6px 0 0; padding-left: 22px; }
  li { margin: 4px 0; }
  .warn { border-color: #f0c36a; background: #fffaf0; }
  button { font: inherit; font-weight: 600; border: 0; border-radius: 10px; padding: 12px 20px; background: var(--ink); color: #fff; cursor: pointer; }
  button:disabled { opacity: .45; cursor: default; }
  .bar { height: 10px; background: var(--line); border-radius: 5px; overflow: hidden; margin: 14px 0 6px; }
  .bar div { height: 100%; width: 0; background: var(--acc); transition: width .2s; }
  #log { font: 13px/1.5 ui-monospace, Menlo, Consolas, monospace; color: var(--muted); white-space: pre-wrap; margin-top: 10px; }
  .ok { color: #17794a; font-weight: 600; }
  .err { color: #b3261e; font-weight: 600; }
  code { background: #f1f3f5; padding: 1px 5px; border-radius: 4px; }
</style>
</head>
<body>
<header>
  <h1>Installer Lyra</h1>
  <p>Système original et non officiel pour calculatrice NumWorks &middot; version __VERSION_LYRA__</p>
</header>
<main>
  <section class="warn">
    <h2>Avant de commencer</h2>
    <ol>
      <li>Utilise <b>Google Chrome</b> ou <b>Microsoft Edge</b> sur un ordinateur, et ferme les onglets de my.numworks.com.</li>
      <li>La calculatrice doit être sur le <b>système officiel NumWorks, version __VERSION_OS__</b>
        (Paramètres &gt; À propos). Sinon, mets-la d'abord à jour sur my.numworks.com.
        Si Lyra est déjà installée, appuie sur le bouton <b>RESET</b> au dos pour revenir au système officiel.</li>
      <li>L'installation efface la plupart des données de la calculatrice (scripts Python compris) : sauvegarde-les avant.</li>
    </ol>
  </section>
  <section>
    <h2>Installation</h2>
    <ol>
      <li>Branche la calculatrice à l'ordinateur avec un câble USB qui transfère les données.
        L'écran « Calculatrice connectée » s'affiche.</li>
      <li>Clique sur le bouton, choisis la calculatrice NumWorks dans la fenêtre de Chrome, puis attends la fin.</li>
    </ol>
    <p><button id="go">Installer Lyra</button></p>
    <div class="bar"><div id="bar"></div></div>
    <div id="log"></div>
  </section>
  <section>
    <h2>Après l'installation</h2>
    <ol>
      <li>La calculatrice affiche l'avertissement « UNOFFICIAL SOFTWARE » de NumWorks : appuie sur une touche pour démarrer Lyra.</li>
      <li>Le mode examen n'existe pas dans Lyra. Pour un examen, ou pour revenir au système officiel,
        appuie sur le bouton <b>RESET</b> au dos de la calculatrice.</li>
      <li>Après un RESET ou une panne de batterie, la calculatrice revient au système officiel :
        il suffit de refaire l'installation avec cette page.</li>
    </ol>
  </section>
</main>
<script>
const FILES = __FILES__;

const DNLOAD = 1, GETSTATUS = 3, CLRSTATUS = 4, ABORT = 6;
const S_IDLE = 2, S_DNBUSY = 4, S_DNIDLE = 5, S_MANIFEST = 7, S_UPIDLE = 9;
const logEl = document.getElementById('log'), barEl = document.getElementById('bar'), btn = document.getElementById('go');
const log = (t, cls) => { const d = document.createElement('div'); d.textContent = t; if (cls) d.className = cls; logEl.appendChild(d); };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function bytesOf(b64) {
  const s = atob(b64), a = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) a[i] = s.charCodeAt(i);
  return a;
}

// Fichier DfuSe : préfixe « DfuSe », cibles, puis éléments (adresse, taille, données)
function parseDfu(buf) {
  const v = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const sig = String.fromCharCode(...buf.slice(0, 5));
  if (sig !== 'DfuSe') throw new Error('fichier DFU invalide');
  const targets = v.getUint8(10);
  let off = 11;
  const elements = [];
  for (let t = 0; t < targets; t++) {
    const n = v.getUint32(off + 270, true);
    off += 274;
    for (let e = 0; e < n; e++) {
      const addr = v.getUint32(off, true), size = v.getUint32(off + 4, true);
      elements.push({ addr, data: buf.slice(off + 8, off + 8 + size) });
      off += 8 + size;
    }
  }
  return elements;
}

// Description de la mémoire : « @Nom/0xADRESSE/n*tailleKg,... »
function parseLayout(str) {
  const parts = str.split('/');
  const segs = [];
  for (let i = 1; i + 1 < parts.length; i += 2) {
    let addr = parseInt(parts[i], 16);
    for (const s of parts[i + 1].split(',')) {
      const m = s.match(/(\d+)\*(\d+)(.)/);
      if (!m) continue;
      let size = parseInt(m[2], 10);
      if (m[3] === 'K') size *= 1024;
      if (m[3] === 'M') size *= 1024 * 1024;
      const count = parseInt(m[1], 10);
      segs.push({ addr, end: addr + count * size, page: size });
      addr += count * size;
    }
  }
  return segs;
}

class Dfu {
  constructor(dev, intf, xfer) { this.dev = dev; this.intf = intf; this.xfer = xfer; }
  out(req, value, data) {
    return this.dev.controlTransferOut({ requestType: 'class', recipient: 'interface', request: req, value, index: this.intf }, data);
  }
  async status() {
    const r = await this.dev.controlTransferIn({ requestType: 'class', recipient: 'interface', request: GETSTATUS, value: 0, index: this.intf }, 6);
    const d = r.data;
    const poll = d.getUint8(1) | (d.getUint8(2) << 8) | (d.getUint8(3) << 16);
    if (poll) await sleep(poll);
    return { status: d.getUint8(0), state: d.getUint8(4) };
  }
  async toIdle() {
    for (let i = 0; i < 4; i++) {
      const s = await this.status();
      if (s.state === S_IDLE) return;
      if (s.state === S_DNIDLE || s.state === S_UPIDLE) await this.out(ABORT, 0);
      else await this.out(CLRSTATUS, 0);
    }
  }
  async command(bytes, what) {
    await this.out(DNLOAD, 0, new Uint8Array(bytes));
    if ((await this.status()).state !== S_DNBUSY) throw new Error(what + ' : refusé par la calculatrice');
    if ((await this.status()).state !== S_DNIDLE) throw new Error(what + ' : échec');
  }
  setAddress(a) { return this.command([0x21, a & 255, (a >> 8) & 255, (a >> 16) & 255, (a >>> 24) & 255], 'adresse'); }
  erase(a) { return this.command([0x41, a & 255, (a >> 8) & 255, (a >> 16) & 255, (a >>> 24) & 255], 'effacement'); }
  async write(addr, data) {
    await this.setAddress(addr);
    await this.out(DNLOAD, 2, data);
    if ((await this.status()).state !== S_DNBUSY) throw new Error('écriture : refusée');
    if ((await this.status()).state !== S_DNIDLE) throw new Error('écriture : échec');
  }
  async leave(addr) {
    await this.setAddress(addr);
    await this.out(DNLOAD, 2, new Uint8Array(0));
    try { await this.status(); } catch (e) { /* la calculatrice redémarre */ }
  }
}

// Taille des blocs annoncée par la calculatrice (descripteur fonctionnel DFU)
async function transferSize(dev) {
  try {
    const r = await dev.controlTransferIn({ requestType: 'standard', recipient: 'device', request: 6, value: 0x0200, index: 0 }, 1024);
    const d = new Uint8Array(r.data.buffer);
    for (let i = 0; i + 1 < d.length && d[i] > 0; i += d[i]) {
      if (d[i + 1] === 0x21 && d[i] >= 7) {
        const n = d[i + 5] | (d[i + 6] << 8);
        if (n > 0) return n;
      }
    }
  } catch (e) { /* valeur par défaut */ }
  return 2048;
}

async function install() {
  logEl.textContent = '';
  barEl.style.width = '0';
  if (!navigator.usb) {
    log('Ce navigateur ne permet pas l\'accès USB. Ouvre cette page dans Chrome ou Edge sur un ordinateur.', 'err');
    return;
  }
  let dev;
  try {
    dev = await navigator.usb.requestDevice({ filters: [{ vendorId: 0x0483, productId: 0xa291 }, { vendorId: 0x0483, productId: 0xa51a }, { vendorId: 0x0483, productId: 0xdf11 }] });
  } catch (e) {
    log('Aucune calculatrice choisie.', 'err');
    return;
  }
  btn.disabled = true;
  try {
    await dev.open();
    if (dev.configuration === null) await dev.selectConfiguration(1);
    const model = 'n0' + dev.deviceVersionMajor + dev.deviceVersionMinor + dev.deviceVersionSubminor;
    log('Modèle détecté : ' + model.toUpperCase());
    if (!['n0110', 'n0115', 'n0120'].includes(model)) throw new Error('modèle non pris en charge par Lyra (' + model + ')');
    const itf = dev.configuration.interfaces.find((i) => i.alternates.some((a) => a.interfaceClass === 0xfe && a.interfaceSubclass === 1));
    if (!itf) throw new Error('interface de mise à jour introuvable : la calculatrice est-elle sur l\'écran « Calculatrice connectée » ?');
    const alt = itf.alternates[0];
    await dev.claimInterface(itf.interfaceNumber);
    await dev.selectAlternateInterface(itf.interfaceNumber, alt.alternateSetting);
    const layoutStr = alt.interfaceName || '';
    const segs = parseLayout(layoutStr);
    const hasA = segs.some((s) => s.addr === 0x90000000), hasB = segs.some((s) => s.addr === 0x90400000);
    // L'ordinateur ne peut écrire que dans l'emplacement libre :
    // s'il voit l'emplacement A, le système officiel tourne dans B, et inversement.
    let slot;
    if (hasA && !hasB) slot = 'A';
    else if (hasB && !hasA) slot = 'B';
    else throw new Error('état de la calculatrice inattendu (' + layoutStr + '). Appuie sur RESET au dos, puis réessaie.');
    log('Emplacement libre : ' + slot);
    const elements = parseDfu(bytesOf(FILES[model + '.' + slot]));
    const dfu = new Dfu(dev, itf.interfaceNumber, await transferSize(dev));
    await dfu.toIdle();
    const total = elements.reduce((n, e) => n + e.data.length, 0);
    let done = 0;
    for (const el of elements) {
      // effacement des pages touchées
      const end = el.addr + el.data.length;
      for (let a = el.addr; a < end;) {
        const seg = segs.find((s) => a >= s.addr && a < s.end);
        if (!seg) break;  // zone sans effacement préalable
        const page = a - ((a - seg.addr) % seg.page);
        await dfu.erase(page);
        a = page + seg.page;
      }
      // écriture par blocs
      for (let o = 0; o < el.data.length; o += dfu.xfer) {
        const chunk = el.data.slice(o, Math.min(o + dfu.xfer, el.data.length));
        await dfu.write(el.addr + o, chunk);
        done += chunk.length;
        barEl.style.width = (100 * done / total).toFixed(1) + '%';
      }
    }
    log('Lyra est écrite. Démarrage…');
    await dfu.leave(slot === 'A' ? 0x90010000 : 0x90410000);
    log('Terminé : la calculatrice démarre sur Lyra (appuie sur une touche après l\'avertissement).', 'ok');
  } catch (e) {
    log('Erreur : ' + (e && e.message ? e.message : e), 'err');
    log('Rien n\'est cassé : appuie sur RESET au dos pour revenir au système officiel, puis réessaie.');
  } finally {
    try { await dev.close(); } catch (e) { /* déjà fermée */ }
    btn.disabled = false;
  }
}

btn.addEventListener('click', install);
</script>
</body>
</html>
'''

page = (PAGE.replace('__FILES__', json.dumps(fichiers))
        .replace('__VERSION_LYRA__', '1.0')
        .replace('__VERSION_OS__', version))
open(sortie, 'w', encoding='utf-8').write(page)
print(sortie, len(page) // 1024, 'Ko')
