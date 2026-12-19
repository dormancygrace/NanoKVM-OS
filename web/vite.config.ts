import { existsSync, readFileSync } from 'node:fs';
import { env } from 'node:process';
import { fileURLToPath } from 'node:url';
import tailwindcss from '@tailwindcss/vite';
import react from '@vitejs/plugin-react';
import { createLogger, defineConfig, normalizePath, type Plugin } from 'vite';

// MSW's service worker is only needed with `--mode mocked`. It lives outside
// public/ so that production builds do not ship it; this plugin serves it
// (dev server) or emits it (build) in mocked mode only.
const mswWorker = 'mockServiceWorker.js';
const mswWorkerUrl = new URL(`./msw/${mswWorker}`, import.meta.url);

function mockServiceWorker(): Plugin {
  return {
    name: 'nanokvm-mock-service-worker',
    configureServer(server) {
      server.middlewares.use(`/${mswWorker}`, (_req, res) => {
        res.setHeader('Content-Type', 'text/javascript');
        res.end(readFileSync(mswWorkerUrl));
      });
    },
    generateBundle() {
      this.emitFile({ type: 'asset', fileName: mswWorker, source: readFileSync(mswWorkerUrl) });
    }
  };
}

// The device serves every asset itself over TLS on one slow core, so each
// request is costly. Automatic splitting produced about 200 chunks, most of
// them a few hundred bytes (single icons, antd helpers, API wrappers) for
// every distinct set of lazy importers; the desktop page needed 130 requests.
// These groups merge them:
// - antd-startup and vendor: Ant Design and the other initial dependencies;
// - icons, antd-icons: all icons, which the desktop page mostly needs anyway;
// - antd: still split by the set of lazy chunks that use it, but with small
//   sets merged into a neighbour;
// - app: the API wrappers and atoms, which are small and widely shared.
// Merging small sets can create import cycles between chunks (it did for app
// code split the same way); keep the chunks free of cycles.
// Large optional parts (terminal, AI agent, virtual keyboard, settings pages,
// players, locales) stay lazily loaded chunks of their own.
const htmlOrMain = /\.html$|[\\/]src[\\/]main\.tsx$/;
// These small helpers are already part of desktop startup and shared by its
// optional panels/players. Keep them together instead of fetching each one.
// UI pages and recorder implementations remain separate lazy chunks.
// Validate every listed path: a rename must update the group instead of
// silently turning the module back into an extra startup request.
const desktopHelpers = new Set(
  [
    'lib/atx.ts',
    'lib/capture-control.ts',
    'lib/clipboard.ts',
    'lib/date-time.ts',
    'lib/encoder.ts',
    'lib/keymap.ts',
    'lib/recording-audio.ts',
    'lib/recording-source.ts',
    'lib/screen-text.ts',
    'lib/screenshot.ts',
    'lib/usb-audio-stream.ts',
    'lib/video-audio.ts',
    'lib/audio-sdp.ts',
    'lib/webrtc-audio-recording.ts',
    'lib/visible-poll.ts',
    'lib/update-components.ts',
    'hooks/useDeviceTime.ts',
    'pages/terminal/launch.ts',
    'components/icons/icon-base.tsx',
    'components/icons/robot.tsx',
    'components/icons/rustdesk.tsx'
  ].map((name) => {
    const file = fileURLToPath(new URL(`./src/${name}`, import.meta.url));
    if (!existsSync(file))
      throw new Error(`Missing desktop helper: ${name}; update desktopHelpers`);
    return normalizePath(file);
  })
);
const antdModules = /[\\/]node_modules[\\/].*(antd|@rc-component|rc-[a-z-]+|@ant-design)[\\/]/;
const codeSplitting = {
  groups: [
    {
      name: 'desktop-shared',
      test: (id: string) => desktopHelpers.has(normalizePath(id)),
      priority: 2
    },
    { name: 'antd-startup', tags: ['$initial' as const], test: antdModules, priority: 11 },
    {
      name: 'vendor',
      tags: ['$initial' as const],
      test: (id: string) => !htmlOrMain.test(id),
      priority: 10
    },
    { name: 'icons', test: /[\\/]node_modules[\\/].*lucide-react[\\/]/, priority: 5 },
    {
      name: 'antd-icons',
      test: /[\\/]node_modules[\\/].*@ant-design[\\/]icons(-svg)?[\\/]/,
      priority: 5
    },
    {
      name: 'antd',
      test: antdModules,
      entriesAware: true,
      entriesAwareMergeThreshold: 96 * 1024,
      priority: 4
    },
    {
      name: 'app',
      test: /[\\/]src[\\/](api|jotai)[\\/]|[\\/]node_modules[\\/].*jotai[\\/]/,
      priority: 3
    }
  ]
};

// The npm bundle embeds the same WASM it exports as a file. Let Vite hash
// that file separately so the device can serve it precompressed.
function ghosttyWasm(): Plugin {
  return {
    name: 'nanokvm-ghostty-wasm',
    apply: 'build',
    enforce: 'pre',
    transform(code, id) {
      if (!normalizePath(id).endsWith('/ghostty-web/dist/ghostty-web.js')) return;
      const external = code.replace(/"data:application\/wasm;base64,[^"]+"/, 'wasmUrl');
      if (external === code) throw Error('Check ghostty-web WASM packaging');
      return "import wasmUrl from 'ghostty-web/ghostty-vt.wasm?url';\n" + external;
    }
  };
}

function fatalWarning(message: string): never {
  throw new Error(message);
}

export default defineConfig(({ command, mode }) => ({
  customLogger:
    command === 'build' && env.NANOKVM_WERROR !== '0'
      ? { ...createLogger(), warn: fatalWarning, warnOnce: fatalWarning }
      : undefined,
  plugins: [
    ghosttyWasm(),
    react(),
    tailwindcss(),
    ...(mode === 'mocked' ? [mockServiceWorker()] : [])
  ],
  resolve: {
    tsconfigPaths: true
  },
  server: {
    port: 3001
  },
  build: {
    // Keep the first-render Ant Design code and the other startup dependencies in separate chunks.
    chunkSizeWarningLimit: 800,
    rolldownOptions: {
      output: {
        codeSplitting,
        // entriesAware chunks are named after every importer ("antd~a~b~…");
        // keep only the group name.
        chunkFileNames: (chunk) => `assets/${chunk.name.split('~')[0]}-[hash].js`
      }
    }
  }
}));
