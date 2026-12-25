import { fileURLToPath } from 'node:url';
import tailwindcss from '@tailwindcss/vite';
import react from '@vitejs/plugin-react';
import { defineConfig } from 'vite';

const path = (name: string) => fileURLToPath(new URL(name, import.meta.url));

export default defineConfig({
  root: path('.'),
  base: './',
  publicDir: path('../public'),
  define: {
    localStorage: 'globalThis.demoPreferences',
    sessionStorage: 'globalThis.demoSession',
    'window.localStorage': 'globalThis.demoPreferences',
    'window.sessionStorage': 'globalThis.demoSession'
  },
  plugins: [
    react(),
    tailwindcss(),
    {
      enforce: 'pre',
      name: 'demo-device',
      resolveId(source, importer) {
        if (importer?.endsWith('/src/pages/desktop/index.tsx') && source === './screen')
          return path('display.tsx');
        if (
          importer?.endsWith('/src/pages/terminal/index.tsx') &&
          ['./shell.ts', './serial.ts'].includes(source)
        )
          return path('terminal.ts');
      },
      transform(code, id) {
        if (!id.startsWith(path('../src/'))) return;
        return code.replace(/(["'])\/nanokvm-os-connection/g, '$1./nanokvm-os-connection');
      }
    }
  ],
  resolve: {
    alias: [
      { find: /^@\/lib\/http(\.ts)?$/, replacement: path('api.tsx') },
      { find: '@/hooks/useOpenConsole.ts', replacement: path('open-console.ts') },
      { find: '@', replacement: path('../src') }
    ]
  },
  build: { outDir: path('../dist-demo'), emptyOutDir: true }
});
