import { join } from 'node:path';
import { pathToFileURL } from 'node:url';
import type { BrowserWindow as BW } from 'electron';
import { BrowserWindow, app, session } from 'electron';

export const isDev = !app.isPackaged && !!process.env['ELECTRON_RENDERER_URL'];

const rendererFile = join(__dirname, '../renderer/index.html');

/** The only URL the main window may be on: the dev server in `npm run dev`, else the packaged index.html. */
export function trustedRendererUrl(): string {
  return isDev ? (process.env['ELECTRON_RENDERER_URL'] as string) : pathToFileURL(rendererFile).href;
}

/** True when `url` is the trusted renderer (ignoring a hash or query). */
export function isTrustedUrl(url: string): boolean {
  if (!url) return false;
  const base = trustedRendererUrl().replace(/\/+$/, '');
  return url === base || url.startsWith(`${base}/`) || url.startsWith(`${base}#`) || url.startsWith(`${base}?`);
}

export function createMainWindow(): BW {
  const win = new BrowserWindow({
    width: 1000,
    height: 600,
    resizable: false,
    maximizable: false,
    fullscreenable: false,
    frame: false,
    show: false,
    backgroundColor: '#0d1117',
    title: __LAUNCHER_NAME__,
    webPreferences: {
      preload: join(__dirname, '../preload/index.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      webSecurity: true,
      allowRunningInsecureContent: false,
      devTools: isDev,
      spellcheck: false,
    },
  });
  win.removeMenu();

  const wc = win.webContents;
  const block = (e: { preventDefault(): void }, url: string) => {
    if (!isTrustedUrl(url)) e.preventDefault();
  };
  wc.on('will-navigate', block);
  wc.on('will-redirect', block);
  wc.on('will-attach-webview', (e) => e.preventDefault());
  wc.setWindowOpenHandler(() => ({ action: 'deny' }));

  win.once('ready-to-show', () => win.show());
  return win;
}

/** Session-wide hardening: no permission is ever granted. (The CSP is a meta tag in the renderer's index.html.) */
export function hardenSession(): void {
  const ses = session.defaultSession;
  ses.setPermissionRequestHandler((_wc, _perm, cb) => cb(false));
  ses.setPermissionCheckHandler(() => false);
}

export function loadRenderer(win: BW): Promise<void> {
  return isDev ? win.loadURL(trustedRendererUrl()) : win.loadFile(rendererFile);
}
