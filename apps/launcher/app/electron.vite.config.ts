import { resolve } from 'node:path';
import react from '@vitejs/plugin-react';
import { defineConfig } from 'electron-vite';

// Build-time constants. LAUNCHER_SERVER is baked into the bundle: the packaged app can only talk to this server.
const server = (process.env.LAUNCHER_SERVER ?? 'https://leetserver.ddns.net').replace(/\/+$/, '');
const name = process.env.LAUNCHER_NAME ?? 'Launcher';
const realmlist = process.env.LAUNCHER_REALMLIST ?? new URL(server).hostname;

const define = {
  __LAUNCHER_SERVER__: JSON.stringify(server),
  __LAUNCHER_NAME__: JSON.stringify(name),
  __LAUNCHER_REALMLIST__: JSON.stringify(realmlist),
};

export default defineConfig({
  main: {
    define,
    build: { rollupOptions: { input: { index: resolve(__dirname, 'src/main/index.ts') } } },
  },
  preload: {
    define,
    build: {
      // Sandboxed preload scripts must be CommonJS.
      rollupOptions: {
        input: { index: resolve(__dirname, 'src/preload/index.ts') },
        output: { format: 'cjs', entryFileNames: '[name].js' },
      },
    },
  },
  renderer: {
    define,
    plugins: [
      react(),
      {
        // The dev server injects inline scripts (HMR, react-refresh), so the strict CSP applies to built output only.
        name: 'dev-csp',
        apply: 'serve',
        transformIndexHtml: (html: string) =>
          html.replace(
            /<meta\s+http-equiv="Content-Security-Policy"[\s\S]*?\/>/,
            '<meta http-equiv="Content-Security-Policy" content="' +
              [
                "default-src 'self'",
                "script-src 'self' 'unsafe-inline'",
                "style-src 'self' 'unsafe-inline'",
                "img-src 'self' data:",
                "connect-src 'self' ws:",
              ].join('; ') +
              '" />',
          ),
      },
    ],
    root: resolve(__dirname, 'src/renderer'),
    build: { rollupOptions: { input: { index: resolve(__dirname, 'src/renderer/index.html') } } },
  },
});
