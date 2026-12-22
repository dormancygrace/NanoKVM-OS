import { fileURLToPath } from 'node:url';
import tailwindcss from '@tailwindcss/vite';
import react from '@vitejs/plugin-react';
import { defineConfig } from 'vite';

const path = (name: string) => fileURLToPath(new URL(name, import.meta.url));

export default defineConfig({
  root: path('.'),
  base: './',
  publicDir: false,
  plugins: [react(), tailwindcss()],
  resolve: {
    alias: [
      { find: /^@\/hooks\/use(HostSensors|KvmChannelChoice)\.ts$/, replacement: path('device.ts') },
      { find: '@', replacement: path('../src') }
    ]
  },
  build: { outDir: path('../dist-demo'), emptyOutDir: true }
});
