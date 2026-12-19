declare module '@micropython/micropython-webassembly-pyscript/micropython.mjs' {
  export interface MicroPython {
    FS: { mkdir(p: string): void; writeFile(p: string, data: string): void }
    globals: { get(k: string): unknown; set(k: string, v: unknown): void; delete(k: string): void }
    registerJsModule(name: string, mod: Record<string, unknown>): void
    runPython(code: string): unknown
    runPythonAsync(code: string): Promise<unknown>
  }
  export function loadMicroPython(opts: {
    url?: string; heapsize?: number; pystack?: number; linebuffer?: boolean
    stdout?: (b: Uint8Array) => void; stderr?: (b: Uint8Array) => void
  }): Promise<MicroPython>
}
