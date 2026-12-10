import type { IpcMainInvokeEvent, WebContents } from 'electron';
import { ipcMain } from 'electron';
import type { AppInfo, Result, UpdaterState } from '../shared/types';
import { CHANNELS } from '../shared/types';
import {
  ArgError,
  parseAfterLaunch,
  parseEmail,
  parseInvite,
  parsePassword,
  parsePatchMode,
  parseUsername,
  parseWindowControl,
} from './args';
import { UserError, toErrorView } from './errors';
import type { Logger } from './logger';
import type { LauncherService } from './service';
import type { SelfUpdater } from './selfupdate';

export interface IpcDeps {
  service: LauncherService;
  updater: SelfUpdater;
  info: AppInfo;
  logger: Logger;
  getWebContents: () => WebContents | null;
  isTrustedUrl: (url: string) => boolean;
  windowControl: (a: 'minimize' | 'close') => void;
  openLogsFolder: () => Promise<void>;
  /** Swaps the new exe in, relaunches it and quits. */
  installUpdate: () => Promise<void>;
}

/** Only the main window's own renderer page may call in: right WebContents and the trusted URL. */
export function senderTrusted(e: IpcMainInvokeEvent, deps: Pick<IpcDeps, 'getWebContents' | 'isTrustedUrl'>): boolean {
  const wc = deps.getWebContents();
  if (!wc || e.sender !== wc) return false;
  const url = e.senderFrame?.url;
  return typeof url === 'string' && deps.isTrustedUrl(url);
}

export function registerIpc(deps: IpcDeps): void {
  const { service, updater, logger } = deps;
  const untrusted: Result<never> = { ok: false, error: { message: 'Request refused.', code: 'untrusted' } };

  const handle = <T>(channel: string, fn: (...args: unknown[]) => Promise<T> | T): void => {
    ipcMain.handle(channel, async (e, ...args): Promise<Result<T>> => {
      if (!senderTrusted(e, deps)) {
        logger.warn(`refused IPC ${channel} from an untrusted sender`);
        return untrusted;
      }
      try {
        return { ok: true, data: await fn(...args) };
      } catch (err) {
        if (err instanceof ArgError) return { ok: false, error: { message: 'Invalid request.', code: 'bad_request' } };
        const view = toErrorView(err);
        if (view.code === 'unknown') logger.error(`IPC ${channel} failed`, err);
        return { ok: false, error: view };
      }
    });
  };
  // Channels whose result is not a Result<T> (cannot fail).
  const handlePlain = <T>(channel: string, fn: (...args: unknown[]) => Promise<T> | T, fallback: T): void => {
    ipcMain.handle(channel, async (e, ...args) => (senderTrusted(e, deps) ? await fn(...args) : fallback));
  };

  handlePlain(CHANNELS.getInfo, () => deps.info, deps.info);
  handlePlain(
    CHANNELS.windowControl,
    (a) => {
      deps.windowControl(parseWindowControl(a));
    },
    undefined,
  );
  handlePlain<UpdaterState>(CHANNELS.getUpdaterState, () => updater.getState(), updater.getState());

  handle(CHANNELS.login, (u, p) => service.login(parseUsername(u), parsePassword(p)));
  handle(CHANNELS.register, (c, u, p, m) =>
    service.register(parseInvite(c), parseUsername(u), parsePassword(p), parseEmail(m)),
  );
  handle(CHANNELS.logout, () => service.logout());
  handle(CHANNELS.changePassword, async (a, b) => {
    await service.changePassword(parsePassword(a), parsePassword(b));
    return null;
  });
  handle(CHANNELS.getAuthState, () => service.getAuthState());
  handle(CHANNELS.getStatus, () => service.getStatus());
  handle(CHANNELS.getSettings, () => service.getSettings());
  handle(CHANNELS.pickWowFolder, () => service.pickWowFolder());
  handle(CHANNELS.setAfterLaunch, (v) => service.setAfterLaunch(parseAfterLaunch(v)));
  handle(CHANNELS.openLogsFolder, async () => {
    await deps.openLogsFolder();
    return null;
  });
  handle(CHANNELS.runPatch, (m) => service.runPatch(parsePatchMode(m)));
  handle(CHANNELS.cancelPatch, () => {
    service.cancel();
    return null;
  });
  handle(CHANNELS.installUpdate, async () => {
    if (service.busy) throw new UserError('Finish the current update first.');
    await deps.installUpdate();
    return null;
  });
}
