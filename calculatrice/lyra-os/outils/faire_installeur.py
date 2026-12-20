#!/usr/bin/env python3
"""Lyra : fabrique la page d'installation (un seul fichier HTML à ouvrir dans Chrome).

  python3 outils/faire_installeur.py <dossier des .dfu> <fichier de sortie .html> <version>

Le dossier doit contenir n0110/, n0115/ et n0120/ avec lyra.A.dfu et lyra.B.dfu.
La page parle à la calculatrice par WebUSB avec le protocole DFU standard (DfuSe) :
elle lit le modèle, repère l'emplacement libre (A ou B), y écrit Lyra puis la lance.

<version> est la version proposée par défaut. Le système officiel ne lance un logiciel
non officiel que s'il annonce la même version que lui : la page écrit dans l'en-tête de
Lyra la version tapée par l'utilisateur (Paramètres > À propos de sa calculatrice).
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
  input { font: inherit; font-weight: 600; padding: 6px 8px; border: 1px solid #c9d0d6; border-radius: 8px; margin-left: 6px; }
  .hint { font-size: 14px; color: var(--muted); margin-left: 8px; }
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
      <li>La calculatrice doit être sur le <b>système officiel NumWorks</b> (versions 25 et 26).
        Si Lyra tourne déjà, appuie sur le bouton <b>RESET</b> au dos pour revenir au système officiel.</li>
      <li>L'installation efface la plupart des données de la calculatrice (scripts Python compris) : sauvegarde-les avant.</li>
    </ol>
  </section>
  <section>
    <h2>Installation</h2>
    <ol>
      <li>Branche la calculatrice à l'ordinateur avec un câble USB qui transfère les données.
        L'écran « Calculatrice connectée » s'affiche.</li>
      <li>Recopie la version du système de ta calculatrice (Paramètres &gt; À propos &gt; Version).</li>
      <li>Clique sur le bouton, choisis la calculatrice NumWorks dans la fenêtre de Chrome, puis attends la fin.</li>
    </ol>
    <p><label>Version du système de la calculatrice :
      <input id="ver" value="__VERSION_OS__" size="9" spellcheck="false" autocomplete="off"></label>
      <span id="verinfo" class="hint"></span></p>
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
      <li>Si la calculatrice affiche « OFFICIAL UPGRADE REQUIRED », la version tapée n'est pas
        celle de la calculatrice : appuie sur RESET, vérifie la version dans Paramètres &gt; À propos,
        corrige-la ici et recommence.</li>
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

// Descripteurs USB lus directement (Chrome ne remplit pas toujours interfaceName)
async function getDescriptor(dev, value, index, length) {
  const r = await dev.controlTransferIn({ requestType: 'standard', recipient: 'device', request: 6, value, index }, length);
  if (r.status !== 'ok' || !r.data) throw new Error('descripteur USB illisible');
  return new Uint8Array(r.data.buffer, r.data.byteOffset, r.data.byteLength);
}

async function readConfiguration(dev) {
  const head = await getDescriptor(dev, 0x0200, 0, 9);
  const total = head[2] | (head[3] << 8);
  return getDescriptor(dev, 0x0200, 0, total);
}

async function readString(dev, index) {
  const d = await getDescriptor(dev, 0x0300 | index, 0x0409, 255);
  let s = '';
  for (let i = 2; i + 1 < Math.min(d[0], d.length); i += 2) s += String.fromCharCode(d[i] | (d[i + 1] << 8));
  return s;
}

// Description de la mémoire annoncée par l'interface de mise à jour (« @Flash/0x9…/… »)
async function readLayout(dev, itfNumber, altSetting, alt) {
  if (alt.interfaceName && alt.interfaceName.startsWith('@')) return alt.interfaceName;
  const cfg = await readConfiguration(dev);
  for (let i = 0; i + 1 < cfg.length && cfg[i] > 0; i += cfg[i]) {
    if (cfg[i + 1] === 4 && cfg[i] >= 9 && cfg[i + 2] === itfNumber && cfg[i + 3] === altSetting && cfg[i + 8])
      return readString(dev, cfg[i + 8]);
  }
  return '';
}

// Taille des blocs annoncée par la calculatrice (descripteur fonctionnel DFU)
async function transferSize(dev) {
  try {
    const d = await readConfiguration(dev);
    for (let i = 0; i + 1 < d.length && d[i] > 0; i += d[i]) {
      if (d[i + 1] === 0x21 && d[i] >= 7) {
        const n = d[i + 5] | (d[i + 6] << 8);
        if (n > 0) return n;
      }
    }
  } catch (e) { /* valeur par défaut */ }
  return 2048;
}

// Version du système officiel tapée par l'utilisateur
const verEl = document.getElementById('ver'), verInfo = document.getElementById('verinfo');
try { const v = localStorage.getItem('lyra-version'); if (v) verEl.value = v; } catch (e) { /* page locale */ }
function checkVersion() {
  const v = verEl.value.trim();
  if (!/^\d{1,2}\.\d{1,2}\.\d{1,2}$/.test(v)) { verInfo.textContent = 'format attendu : 26.4.1'; return null; }
  const major = parseInt(v, 10);
  verInfo.textContent = (major === 25 || major === 26) ? '' : 'version non vérifiée : Lyra est prévue pour les versions 25 et 26';
  return v;
}
verEl.addEventListener('input', checkVersion);
checkVersion();

// En-tête de Lyra (début du premier élément) : 0xDEC0EDFE puis la version attendue (8 octets)
function setExpectedVersion(elements, slotAddr, version) {
  const el = elements.find((e) => e.addr === slotAddr);
  if (!el) throw new Error('en-tête de Lyra introuvable dans le fichier');
  const d = el.data;
  if (d[0] !== 0xfe || d[1] !== 0xed || d[2] !== 0xc0 || d[3] !== 0xde) throw new Error('en-tête de Lyra invalide');
  for (let i = 0; i < 8; i++) d[4 + i] = i < version.length ? version.charCodeAt(i) : 0;
}

class Problem extends Error {
  constructor(msg, advice) { super(msg); this.advice = advice; }
}

async function install() {
  logEl.textContent = '';
  barEl.style.width = '0';
  if (!navigator.usb) {
    log('Ce navigateur ne permet pas l\'accès USB. Ouvre cette page dans Chrome ou Edge sur un ordinateur.', 'err');
    return;
  }
  const version = checkVersion();
  if (!version) {
    log('Tape la version du système de la calculatrice (Paramètres > À propos), par exemple 26.4.1.', 'err');
    verEl.focus();
    return;
  }
  try { localStorage.setItem('lyra-version', version); } catch (e) { /* page locale */ }
  let dev;
  try {
    dev = await navigator.usb.requestDevice({ filters: [{ vendorId: 0x0483, productId: 0xa291 }, { vendorId: 0x0483, productId: 0xa51a }, { vendorId: 0x0483, productId: 0xdf11 }] });
  } catch (e) {
    log('Aucune calculatrice choisie. Si elle n\'apparaît pas dans la liste : vérifie que l\'écran « Calculatrice connectée » est affiché, change de câble (certains câbles ne font que charger) ou de prise USB.', 'err');
    return;
  }
  btn.disabled = true;
  let written = false;
  try {
    try {
      await dev.open();
    } catch (e) {
      throw new Problem('impossible d\'ouvrir la calculatrice (' + e.message + ')',
        'Ferme les onglets my.numworks.com et tout autre programme qui utilise la calculatrice, débranche-la, rebranche-la, puis réessaie.');
    }
    if (dev.configuration === null) await dev.selectConfiguration(1);
    const model = 'n0' + dev.deviceVersionMajor + dev.deviceVersionMinor + dev.deviceVersionSubminor;
    log('Modèle détecté : ' + model.toUpperCase());
    if (dev.productId === 0xdf11)
      throw new Problem('la calculatrice est en mode de secours (récupération)',
        'Appuie sur RESET au dos sans toucher d\'autre touche, attends l\'écran d\'accueil officiel, puis rebranche-la.');
    if (!['n0110', 'n0115', 'n0120'].includes(model))
      throw new Problem('modèle non pris en charge par Lyra (' + model + ')', 'Lyra fonctionne sur les modèles N0110, N0115 et N0120.');
    const itf = dev.configuration.interfaces.find((i) => i.alternates.some((a) => a.interfaceClass === 0xfe && a.interfaceSubclass === 1));
    if (!itf)
      throw new Problem('interface de mise à jour introuvable',
        'Sur la calculatrice, l\'écran « Calculatrice connectée » doit être affiché. Débranche et rebranche le câble.');
    const alt = itf.alternates.find((a) => a.alternateSetting === 0) || itf.alternates[0];
    try {
      await dev.claimInterface(itf.interfaceNumber);
    } catch (e) {
      throw new Problem('la calculatrice est déjà utilisée par un autre programme',
        'Ferme les onglets my.numworks.com (et les autres pages qui parlent à la calculatrice), puis réessaie.');
    }
    await dev.selectAlternateInterface(itf.interfaceNumber, alt.alternateSetting);
    let layoutStr = '';
    try { layoutStr = await readLayout(dev, itf.interfaceNumber, alt.alternateSetting, alt); } catch (e) { /* voir plus bas */ }
    log('Mémoire annoncée : ' + (layoutStr || '(illisible)'));
    const segs = parseLayout(layoutStr);
    // Comme l'outil officiel de NumWorks : si l'emplacement A est inscriptible depuis son
    // début, le système tourne dans B, et inversement (l'emplacement actif est protégé).
    const hasA = segs.some((s) => s.addr === 0x90000000), hasB = segs.some((s) => s.addr === 0x90400000);
    let slot;
    if (hasA && !hasB) slot = 'A';
    else if (hasB && !hasA) slot = 'B';
    else if (!layoutStr)
      throw new Problem('la calculatrice n\'a pas donné la description de sa mémoire',
        'Débranche la calculatrice, attends l\'écran d\'accueil, rebranche-la, puis réessaie. Si cela recommence, essaie un autre câble ou une autre prise USB.');
    else if (hasA && hasB)
      throw new Problem('la calculatrice est en mode de secours',
        'Appuie sur RESET au dos, attends l\'écran d\'accueil officiel, puis rebranche-la.');
    else
      throw new Problem('la calculatrice fait tourner un logiciel non officiel (Lyra ou autre)',
        'Appuie sur RESET au dos pour revenir au système officiel, puis réessaie.');
    log('Emplacement libre : ' + slot + ' · version annoncée par Lyra : ' + version);
    const elements = parseDfu(bytesOf(FILES[model + '.' + slot]));
    setExpectedVersion(elements, slot === 'A' ? 0x90010000 : 0x90410000, version);
    const dfu = new Dfu(dev, itf.interfaceNumber, await transferSize(dev));
    await dfu.toIdle();
    const total = elements.reduce((n, e) => n + e.data.length, 0);
    let done = 0;
    for (const el of elements) {
      // effacement des pages touchées
      const end = el.addr + el.data.length;
      for (let a = el.addr; a < end;) {
        const seg = segs.find((s) => a >= s.addr && a < s.end);
        if (!seg) throw new Problem('zone 0x' + a.toString(16) + ' non inscriptible', 'Appuie sur RESET au dos, puis réessaie.');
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
    written = true;
    log('Lyra est écrite. Démarrage…');
    await dfu.leave(slot === 'A' ? 0x90010000 : 0x90410000);
    log('Terminé : la calculatrice affiche « UNOFFICIAL SOFTWARE », appuie sur une touche pour démarrer Lyra.', 'ok');
    log('Si elle affiche « OFFICIAL UPGRADE REQUIRED », la version tapée n\'est pas la sienne : RESET, puis recommence avec la bonne version.');
  } catch (e) {
    log('Erreur : ' + (e && e.message ? e.message : e), 'err');
    if (e instanceof Problem) log('À faire : ' + e.advice);
    else if (written) log('Lyra est écrite mais la calculatrice n\'a pas répondu à la fin : si elle ne redémarre pas seule, débranche-la.');
    else log('À faire : débranche la calculatrice, rebranche-la (écran « Calculatrice connectée »), puis réessaie. Le système officiel n\'est pas touché.');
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
