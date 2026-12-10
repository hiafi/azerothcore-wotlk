import type {
  AccountView,
  AfterLaunch,
  AuthState,
  PatchMode,
  PatchProgress,
  PatchSummary,
  Settings,
  StatusView,
} from '../shared/types';
import { emailError, inviteError, loginPasswordError, newPasswordError, usernameError } from '../shared/validation';
import type { ApiClient } from './api';
import type { ConfigStore } from './config';
import { HttpError, SessionExpiredError, UserError } from './errors';
import type { HashCache } from './hashing';
import { AbortedError } from './hashing';
import type { Logger } from './logger';
import { nullLogger } from './logger';
import { Patcher } from './patcher';
import { prelaunch } from './prelaunch';
import type { SessionStore } from './session';
import { isWowFolder, resolveWowFolder } from './wowfolder';

type FetchFn = typeof fetch;

export interface ServiceDeps {
  server: string;
  realmlistHost: string;
  api: ApiClient;
  session: SessionStore;
  config: ConfigStore;
  cache: HashCache;
  /** `PORTABLE_EXECUTABLE_DIR`: the folder holding the portable exe, null when not running as the portable exe. */
  portableDir: string | null;
  isWowRunning: () => Promise<boolean>;
  launchWow: (root: string) => Promise<void>;
  /** Native folder dialog; resolves to the chosen path or null when cancelled. */
  pickFolder: (defaultPath: string | null) => Promise<string | null>;
  onProgress: (p: PatchProgress) => void;
  onLaunched: (after: AfterLaunch) => void;
  logger?: Logger;
  fetchImpl?: FetchFn;
  patcherTuning?: Partial<ConstructorParameters<typeof Patcher>[0]>;
}

/** Application logic with no Electron types: auth state, settings, and one patch/launch run at a time. */
export class LauncherService {
  private readonly log: Logger;
  private account: AccountView | null = null;
  private notice: string | null = null;
  private run: AbortController | null = null;
  private triedRestore = false;

  constructor(private readonly deps: ServiceDeps) {
    this.log = deps.logger ?? nullLogger;
  }

  // ---- auth ---------------------------------------------------------------------------------------------------

  private authState(): AuthState {
    const loggedIn = this.deps.session.get() !== null && this.account !== null;
    const notice = this.notice;
    this.notice = null;
    return {
      loggedIn,
      account: loggedIn ? this.account : null,
      tokenPersisted: this.deps.session.persistent,
      secureStorage: this.deps.session.persistent,
      notice,
    };
  }

  /** Drops the session and remembers a message for the login screen. */
  private async expireSession(message: string): Promise<void> {
    await this.deps.session.clear();
    this.account = null;
    this.notice = message;
  }

  /** Confirms a stored token with the server once per start (and again whenever there is no account in memory). */
  async getAuthState(): Promise<AuthState> {
    const token = this.deps.session.get();
    if (token && (!this.account || !this.triedRestore)) {
      this.triedRestore = true;
      try {
        const acc = await this.deps.api.me(token);
        if (acc.banned) await this.expireSession(banMessage(acc));
        else this.account = acc;
      } catch (e) {
        if (e instanceof HttpError && (e.status === 401 || e.status === 403)) {
          await this.expireSession('Your session has expired. Please log in again.');
        } else {
          // Server unreachable: keep the token, but the account is unknown, so stay on the login screen with a hint.
          this.log.warn('could not confirm session', e);
          this.account = null;
          this.notice = 'Could not reach the server to restore your session.';
        }
      }
    }
    return this.authState();
  }

  async login(username: string, password: string): Promise<AuthState> {
    const u = usernameLoose(username);
    const pe = loginPasswordError(password);
    if (!u || pe) throw new UserError(pe ?? 'Enter your username.');
    const res = await this.deps.api.login(u, password);
    await this.deps.session.set(res.token);
    this.account = res.account;
    this.triedRestore = true;
    return this.authState();
  }

  async register(inviteCode: string, username: string, password: string, email?: string): Promise<AuthState> {
    const err =
      inviteError(inviteCode) ?? usernameError(username) ?? newPasswordError(password) ?? emailError(email ?? '');
    if (err) throw new UserError(err);
    const res = await this.deps.api.register(inviteCode.trim(), username.trim(), password, email?.trim() || undefined);
    await this.deps.session.set(res.token);
    this.account = res.account;
    this.triedRestore = true;
    return this.authState();
  }

  async logout(): Promise<AuthState> {
    this.cancel();
    const token = this.deps.session.get();
    if (token) await this.deps.api.logout(token).catch((e) => this.log.warn('logout request failed', e));
    await this.deps.session.clear();
    this.account = null;
    return this.authState();
  }

  async changePassword(currentPassword: string, newPassword: string): Promise<void> {
    const token = this.requireToken();
    const err = loginPasswordError(currentPassword) ?? newPasswordError(newPassword);
    if (err) throw new UserError(err);
    try {
      await this.deps.api.changePassword(token, currentPassword, newPassword);
    } catch (e) {
      if (e instanceof HttpError && e.status === 401) {
        await this.expireSession('Your session has expired. Please log in again.');
        throw new SessionExpiredError();
      }
      throw e;
    }
  }

  async getStatus(): Promise<StatusView> {
    return this.deps.api.status();
  }

  private requireToken(): string {
    const token = this.deps.session.get();
    if (!token) throw new SessionExpiredError('Please log in.');
    return token;
  }

  // ---- settings -----------------------------------------------------------------------------------------------

  async getSettings(): Promise<Settings> {
    const cfg = this.deps.config.get();
    const r = await resolveWowFolder(cfg.wowFolder, this.deps.portableDir);
    return { wowFolder: r.folder, wowFolderValid: r.valid, wowFolderSource: r.source, afterLaunch: cfg.afterLaunch };
  }

  async pickWowFolder(): Promise<Settings> {
    this.assertIdle();
    const current = (await this.getSettings()).wowFolder;
    const chosen = await this.deps.pickFolder(current);
    if (chosen === null) return this.getSettings();
    if (!(await isWowFolder(chosen))) {
      throw new UserError('That folder does not contain Wow.exe. Pick the folder where WoW is installed.');
    }
    await this.deps.config.update({ wowFolder: chosen });
    return this.getSettings();
  }

  async setAfterLaunch(value: AfterLaunch): Promise<Settings> {
    await this.deps.config.update({ afterLaunch: value });
    return this.getSettings();
  }

  // ---- patch + launch -----------------------------------------------------------------------------------------

  get busy(): boolean {
    return this.run !== null;
  }

  private assertIdle(): void {
    if (this.run) throw new UserError('An update is already in progress.');
  }

  cancel(): void {
    this.run?.abort();
  }

  async runPatch(mode: PatchMode): Promise<PatchSummary> {
    this.assertIdle();
    const ctrl = new AbortController();
    this.run = ctrl;
    const summary: PatchSummary = {
      mode,
      checked: 0,
      pendingFiles: 0,
      pendingBytes: 0,
      updated: 0,
      failed: 0,
      failures: [],
      launched: false,
      cache: 'not-run',
      messages: [],
      cancelled: false,
    };
    try {
      const token = this.requireToken();
      const settings = await this.getSettings();
      if (!settings.wowFolder || !settings.wowFolderValid) {
        throw new UserError('Choose your WoW folder first (the folder that contains Wow.exe).');
      }
      const root = settings.wowFolder;
      const writing = mode !== 'check';
      if (writing && (await this.deps.isWowRunning())) {
        throw new UserError('WoW is running. Close the game, then try again.');
      }

      const patcher = new Patcher({
        server: this.deps.server,
        getToken: () => this.deps.session.get() ?? token,
        root,
        cache: this.deps.cache,
        onProgress: this.deps.onProgress,
        signal: ctrl.signal,
        logger: this.log,
        ...(this.deps.fetchImpl ? { fetchImpl: this.deps.fetchImpl } : {}),
        ...this.deps.patcherTuning,
      });

      const entries = await patcher.fetchManifest();
      const scan = await patcher.scan(entries, { verify: mode === 'verify' });
      summary.checked = scan.checked;
      summary.pendingFiles = scan.pending.length;
      summary.pendingBytes = scan.pendingBytes;

      if (mode === 'check') {
        this.finish({ phase: 'done', message: scan.pending.length ? 'Updates available.' : 'Up to date.' });
        return summary;
      }

      if (scan.pending.length > 0) {
        const dl = await patcher.download(scan.pending);
        summary.updated = dl.updated;
        summary.failed = dl.failed.length;
        summary.failures = dl.failed.map((f) => `${f.path}: ${f.message}`);
      }
      if (summary.failed > 0) {
        summary.messages.push(`${summary.failed} file(s) could not be downloaded. Run Update again.`);
        this.finish({ phase: 'error', message: 'Some files failed to download.' });
        return summary;
      }

      if (mode === 'play') {
        this.finish({ phase: 'launching', message: 'Starting WoW...' });
        // Check first: prelaunch rewrites realmlist.wtf and Config.wtf, which must not happen under a running game.
        if (await this.deps.isWowRunning()) throw new UserError('WoW is already running.');
        const pre = await prelaunch({
          root,
          realmlistHost: this.deps.realmlistHost,
          wowRunning: false,
          logger: this.log,
        });
        summary.cache = pre.cache;
        if (pre.cache === 'skipped') summary.messages.push('WoW is running, so the Cache folder was not cleared.');
        if (pre.cache === 'failed') summary.messages.push('The Cache folder could not be fully cleared.');
        await this.deps.launchWow(root);
        summary.launched = true;
        this.finish({ phase: 'done', message: 'WoW started. Have fun!' });
        this.deps.onLaunched((await this.getSettings()).afterLaunch);
      } else {
        this.finish({ phase: 'done', message: 'Your game is up to date.' });
      }
      return summary;
    } catch (e) {
      if (e instanceof AbortedError || ctrl.signal.aborted) {
        summary.cancelled = true;
        this.finish({ phase: 'cancelled', message: 'Cancelled.' });
        return summary;
      }
      if (e instanceof SessionExpiredError) {
        await this.expireSession('Your session has expired. Please log in again.');
      }
      this.finish({ phase: 'error', message: e instanceof Error ? e.message : 'Failed.' });
      throw e;
    } finally {
      await this.deps.cache.save().catch(() => undefined);
      this.run = null;
    }
  }

  private finish(p: { phase: PatchProgress['phase']; message: string }): void {
    this.deps.onProgress({
      phase: p.phase,
      message: p.message,
      fileIndex: 0,
      fileCount: 0,
      bytesDone: 0,
      bytesTotal: 0,
      bytesPerSecond: 0,
      etaSeconds: null,
      files: [],
    });
  }
}

function usernameLoose(raw: string): string | null {
  const u = raw.trim();
  return u.length > 0 && u.length <= 64 ? u : null;
}

function banMessage(acc: AccountView): string {
  const reason = acc.banned && 'reason' in acc.banned && acc.banned.reason ? `: ${acc.banned.reason}` : '';
  return `This account is banned${reason}`;
}
