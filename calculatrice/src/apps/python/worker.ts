/// <reference lib="webworker" />
// Exécution des scripts Python (MicroPython WebAssembly) hors du fil principal.
import { loadMicroPython } from '@micropython/micropython-webassembly-pyscript/micropython.mjs'
import wasmUrl from '@micropython/micropython-webassembly-pyscript/micropython.wasm?url'
import { LIBS, PRELUDE } from './libs'

export interface Cmd { src: string; name: string; single: boolean }
export type ToWorker = { type: 'run'; cmds: Cmd[]; inputs: string[]; skip: number; seed: number; files: { name: string; src: string }[] }
export type FromWorker =
  | { type: 'out'; text: string }
  | { type: 'draw'; ops: unknown[][]; fresh: boolean }
  | { type: 'input' }
  | { type: 'done' }

const post = (m: FromWorker) => (self as unknown as Worker).postMessage(m)
type MP = Awaited<ReturnType<typeof loadMicroPython>>
let mp: MP | null = null

// sortie : on ignore les « skip » premiers caractères (déjà affichés lors d'une exécution précédente)
let skip = 0, count = 0, buf = '', last = 0
const dec = new TextDecoder()
function emit(text: string) {
  for (const ch of text) {
    if (count++ < skip) continue
    buf += ch
  }
  const now = Date.now()
  if (buf && (buf.includes('\n') || buf.length > 200 || now - last > 40)) flush()
}
function flush() { if (buf) { post({ type: 'out', text: buf }); buf = '' } last = Date.now(); flushDraw() }
let ops: unknown[][] = [], opsFresh = false, lastDraw = 0
function flushDraw() { if (ops.length) { post({ type: 'draw', ops, fresh: opsFresh }); ops = []; opsFresh = false } lastDraw = Date.now() }

async function init(files: { name: string; src: string }[]) {
  if (!mp) {
    mp = await loadMicroPython({
      url: wasmUrl, heapsize: 8 * 1024 * 1024, linebuffer: false,
      stdout: (b: Uint8Array) => emit(dec.decode(b, { stream: true })),
      stderr: (b: Uint8Array) => emit(dec.decode(b, { stream: true })),
    })
    mp.registerJsModule('_lyra', {
      draw: (...a: unknown[]) => {
        ops.push(a)
        if (count >= skip) opsFresh = true
        if (ops.length > 800 || Date.now() - lastDraw > 30) { flush() }
      },
      flush: () => flush(),
    })
    const FS = mp.FS
    const mk = (p: string) => { try { FS.mkdir(p) } catch { /* existe */ } }
    mk('/lib'); mk('/lib/matplotlib')
    for (const [path, src] of Object.entries(LIBS)) FS.writeFile('/lib/' + path, src)
  }
  for (const f of files) mp.FS.writeFile('/lib/' + f.name, f.src)
}

let queue: Promise<void> = Promise.resolve()
self.onmessage = (e: MessageEvent<ToWorker>) => { queue = queue.then(() => handle(e.data)).catch(() => {}) }

let seeded = false
async function handle(m: ToWorker) {
  if (m.type !== 'run') return
  await init(m.files)
  const py = mp!
  skip = m.skip; count = 0; buf = ''
  try {
    py.globals.set('_lyra_inputs', JSON.stringify(m.inputs))
    py.runPython(PRELUDE + `\n_lyra_setup(${seeded ? 'None' : m.seed}, _lyra_inputs)\n`)
    seeded = true
    for (const c of m.cmds) {
      py.globals.set('_lyra_src', c.src)
      py.globals.set('_lyra_name', c.name)
      try {
        py.runPython(c.single ? '_lyra_single(_lyra_src)' : '_lyra_exec(_lyra_src, _lyra_name)')
      } catch (err) {
        const msg = String((err as Error).message ?? err)
        if (msg.includes('_LyraNeedInput')) { flush(); post({ type: 'input' }); return }
        emit(cleanTrace(msg))
      }
    }
  } catch (err) {
    emit(String((err as Error).message ?? err))
  }
  flush()
  post({ type: 'done' })
}

// retire les lignes internes de la trace d'erreur
function cleanTrace(msg: string) {
  const lines = msg.split('\n').filter((l) => l.trim() && !l.includes('<stdin>') && !l.includes('_lyra'))
  if (lines[0]?.startsWith('Traceback') && lines.length <= 2) lines.shift()
  return lines.join('\n') + '\n'
}
