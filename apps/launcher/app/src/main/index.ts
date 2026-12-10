import { spawn } from 'node:child_process';
import { dirname, join } from 'node:path';
import type { BrowserWindow } from 'electron';
import { Menu, app, dialog, safeStorage, shell } from 'electron';
import log from 'electron-log/main';
import type { AppInfo, PatchProgress, UpdaterState } from '../shared/types';
import { CHANNELS } from '../shared/types';
import { ApiClient } from './api';
import { ConfigStore } from './config';
import { launchWow, isWowRunning } from './gameprocess';
import { HashCache } from './hashing';
import { registerIpc } from './ipc';
import type { Logger } from './logger';
import { resolveRuntimeConfig } from './runtimeconfig';
import { SelfUpdater } from './selfupdate';
import { SessionStore } from './session';
import { LauncherService } from './service';
import { createMainWindow, hardenSession, isDev, isTrustedUrl, loadRenderer } from './window';

const justUpdated = process.argv.includes('--after-update');

function logger(): Logger {
  return {
    info: (...a) => log.info(...a),
    warn: (...a) => log.warn(...a),
    error: (...a) => log.error(...a),
  };
}

function relaunch(exe: string): Promise<void> {
  return new Promise((resolve, reject) => {
    const child = spawn(exe, ['--after-update'], { cwd: dirname(exe), detached: true, stdio: 'ignore' });
    child.once('error', reject);
    child.once('spawn', () => {
      child.unref();
      resolve();
    });
  });
}

async function main(): Promise<void> {
  if (!app.requestSingleInstanceLock()) {
    app.quit();
    return;
  }

  await app.whenReady();
  log.initialize();
  log.transports.file.resolvePathFn = () => join(app.getPath('userData'), 'logs', 'main.log');
  log.transports.file.maxSize = 1024 * 1024;
  log.transports.console.level = isDev ? 'debug' : false;
  const lg = logger();

  const rc = resolveRuntimeConfig(app.isPackaged, process.env, {
    server: __LAUNCHER_SERVER__,
    realmlist: __LAUNCHER_REALMLIST__,
    name: __LAUNCHER_NAME__,
  });
  const userData = app.getPath('userData');
  const portableFile = app.isPackaged ? (process.env['PORTABLE_EXECUTABLE_FILE'] ?? null) : rc.devPortableFile;
  const portableDir = app.isPackaged
    ? (process.env['PORTABLE_EXECUTABLE_DIR'] ?? null)
    : (rc.devWowDir ?? (rc.devPortableFile ? dirname(rc.devPortableFile) : null));

  const config = new ConfigStore(join(userData, 'config.json'));
  await config.load();
  const cache = new HashCache(join(userData, 'hashcache.json'));
  await cache.load();

  // Linux without a keyring falls back to a plain-text backend: treat that as "no secure storage".
  const secure =
    (await safeStorage.isAsyncEncryptionAvailable()) &&
    !(process.platform === 'linux' && safeStorage.getSelectedStorageBackend() === 'basic_text');
  const session = new SessionStore(
    join(userData, 'session.bin'),
    secure
      ? {
          encrypt: (s) => safeStorage.encryptStringAsync(s),
          decrypt: async (b) => {
            const r = await safeStorage.decryptStringAsync(b);
            return { plain: r.result, reEncrypt: r.shouldReEncrypt };
          },
        }
      : null,
  );
  await session.load();

  let win: BrowserWindow | null = null;
  const send = (channel: string, payload: unknown) => {
    if (win && !win.isDestroyed()) win.webContents.send(channel, payload);
  };

  const info: AppInfo = {
    name: rc.name,
    version: app.getVersion(),
    server: rc.server,
    packaged: app.isPackaged,
    portable: portableFile !== null,
    platform: process.platform,
  };

  const service = new LauncherService({
    server: rc.server,
    realmlistHost: rc.realmlistHost,
    api: new ApiClient({ baseUrl: rc.server }),
    session,
    config,
    cache,
    portableDir,
    isWowRunning: () => isWowRunning(),
    launchWow: (root) => launchWow(root, rc.wowWrapper ? { wrapper: rc.wowWrapper } : {}),
    pickFolder: async (defaultPath) => {
      const opts = {
        title: 'Select your WoW folder (the one containing Wow.exe)',
        properties: ['openDirectory' as const],
        ...(defaultPath ? { defaultPath } : {}),
      };
      const res = win ? await dialog.showOpenDialog(win, opts) : await dialog.showOpenDialog(opts);
      return res.canceled || !res.filePaths[0] ? null : res.filePaths[0];
    },
    onProgress: (p: PatchProgress) => send(CHANNELS.patchProgress, p),
    onLaunched: (after) => {
      if (!win || win.isDestroyed()) return;
      if (after === 'minimize') win.minimize();
      else if (after === 'close') app.quit();
    },
    logger: lg,
  });

  const updater = new SelfUpdater({
    currentVersion: app.getVersion(),
    server: rc.server,
    exePath: portableFile,
    onState: (s: UpdaterState) => send(CHANNELS.updaterState, s),
    relaunch,
    justUpdated,
    logger: lg,
  });

  app.on('second-instance', () => {
    if (win) {
      if (win.isMinimized()) win.restore();
      win.focus();
    }
  });
  app.on('window-all-closed', () => app.quit());
  // Closing mid-download keeps the .part files and their sidecars, so the next run resumes.
  app.on('before-quit', () => service.cancel());
  process.on('unhandledRejection', (e) => lg.error('unhandled rejection', e));

  hardenSession();
  Menu.setApplicationMenu(null);

  win = createMainWindow();
  registerIpc({
    service,
    updater,
    info,
    logger: lg,
    getWebContents: () => (win && !win.isDestroyed() ? win.webContents : null),
    isTrustedUrl,
    windowControl: (a) => {
      if (!win) return;
      if (a === 'minimize') win.minimize();
      else win.close();
    },
    openLogsFolder: async () => {
      const dir = join(userData, 'logs');
      await shell.openPath(dir);
    },
    installUpdate: async () => {
      // Let the new instance take the single-instance lock; take it back if the swap fails.
      app.releaseSingleInstanceLock();
      try {
        await updater.install();
      } catch (e) {
        app.requestSingleInstanceLock();
        throw e;
      }
      app.quit();
    },
  });
  await loadRenderer(win);

  void updater.cleanupOld();
  void updater.check();
}

main().catch((e) => {
  console.error(e);
  try {
    dialog.showErrorBox('Launcher failed to start', e instanceof Error ? e.message : String(e));
  } catch {
    // dialog unavailable before ready
  }
  app.exit(1);
});
