import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'

export default defineConfig({
  base: './',
  plugins: [react()],
  optimizeDeps: { exclude: ['@micropython/micropython-webassembly-pyscript'] },
  build: { target: 'es2022', assetsInlineLimit: 0 },
  worker: { format: 'es' },
})
