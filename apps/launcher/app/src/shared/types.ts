// Types and channel names shared by main, preload and renderer. No runtime imports from Electron or Node here.

export type Result<T> = { ok: true; data: T } | { ok: false; error: ErrorView };

export interface ErrorView {
  message: string;
  status?: number;
  code?: string;
}

export interface AccountView {
  username: string;
  joindate: string | null;
  last_login: string | null;
  banned?: { reason?: string; unbanDate?: string | null } | null;
}

export interface AppInfo {
  name: string;
  version: string;
  server: string;
  packaged: boolean;
  portable: boolean;
  platform: string;
}

export interface AuthState {
  loggedIn: boolean;
  account: AccountView | null;
  /** True when the session token is stored on disk (OS-encrypted); false when it lives in memory only. */
  tokenPersisted: boolean;
  /** False when the OS cannot encrypt the token (for example Linux without a keyring). */
  secureStorage: boolean;
  /** A one-time message for the login screen (session expired, banned, ...). */
  notice: string | null;
}

export interface RealmView {
  id: number;
  name: string;
  port: number | null;
  up: boolean;
}

export interface NewsItem {
  title: string;
  body: string;
  date: string | null;
}

export interface StatusView {
  authserverUp: boolean | null;
  realms: RealmView[];
  online: number | null;
  news: NewsItem[];
  updatedAt: string | null;
}

export type AfterLaunch = 'minimize' | 'close' | 'stay';

export interface Settings {
  wowFolder: string | null;
  wowFolderValid: boolean;
  /** Where the folder came from: saved by the player, defaulted to the exe's folder, or not set. */
  wowFolderSource: 'config' | 'portable' | 'none';
  afterLaunch: AfterLaunch;
}

export type PatchMode = 'check' | 'update' | 'verify' | 'play';

export type PatchPhase =
  'idle' | 'manifest' | 'hashing' | 'downloading' | 'finalizing' | 'launching' | 'done' | 'error' | 'cancelled';

export interface FileProgress {
  path: string;
  done: number;
  total: number;
}

export interface PatchProgress {
  phase: PatchPhase;
  message: string;
  /** Hashing: files looked at / total. Downloading: files finished / files to download. */
  fileIndex: number;
  fileCount: number;
  bytesDone: number;
  bytesTotal: number;
  bytesPerSecond: number;
  etaSeconds: number | null;
  files: FileProgress[];
}

export interface PatchSummary {
  mode: PatchMode;
  checked: number;
  /** Files that were missing or different when the check ran. */
  pendingFiles: number;
  pendingBytes: number;
  updated: number;
  failed: number;
  failures: string[];
  launched: boolean;
  /** Cache folder state for a launch: cleared, absent, or why it was left alone. */
  cache: 'cleared' | 'absent' | 'skipped' | 'failed' | 'not-run';
  messages: string[];
  cancelled: boolean;
}

export type UpdaterPhase = 'idle' | 'checking' | 'downloading' | 'ready' | 'uptodate' | 'unavailable' | 'error';

export interface UpdaterState {
  phase: UpdaterPhase;
  currentVersion: string;
  newVersion: string | null;
  progress: number | null;
  message: string | null;
}

export type WindowControl = 'minimize' | 'close';

/** The typed surface the preload exposes as `window.launcher`. */
export interface LauncherApi {
  getInfo(): Promise<AppInfo>;
  windowControl(action: WindowControl): Promise<void>;
  login(username: string, password: string): Promise<Result<AuthState>>;
  register(inviteCode: string, username: string, password: string, email?: string): Promise<Result<AuthState>>;
  logout(): Promise<Result<AuthState>>;
  changePassword(currentPassword: string, newPassword: string): Promise<Result<null>>;
  getAuthState(): Promise<Result<AuthState>>;
  getStatus(): Promise<Result<StatusView>>;
  getSettings(): Promise<Result<Settings>>;
  pickWowFolder(): Promise<Result<Settings>>;
  setAfterLaunch(value: AfterLaunch): Promise<Result<Settings>>;
  openLogsFolder(): Promise<Result<null>>;
  runPatch(mode: PatchMode): Promise<Result<PatchSummary>>;
  cancelPatch(): Promise<Result<null>>;
  getUpdaterState(): Promise<UpdaterState>;
  installUpdate(): Promise<Result<null>>;
  onPatchProgress(cb: (p: PatchProgress) => void): () => void;
  onUpdaterState(cb: (s: UpdaterState) => void): () => void;
}

export const CHANNELS = {
  getInfo: 'launcher:get-info',
  windowControl: 'launcher:window-control',
  login: 'launcher:login',
  register: 'launcher:register',
  logout: 'launcher:logout',
  changePassword: 'launcher:change-password',
  getAuthState: 'launcher:get-auth-state',
  getStatus: 'launcher:get-status',
  getSettings: 'launcher:get-settings',
  pickWowFolder: 'launcher:pick-wow-folder',
  setAfterLaunch: 'launcher:set-after-launch',
  openLogsFolder: 'launcher:open-logs-folder',
  runPatch: 'launcher:run-patch',
  cancelPatch: 'launcher:cancel-patch',
  getUpdaterState: 'launcher:get-updater-state',
  installUpdate: 'launcher:install-update',
  patchProgress: 'launcher:patch-progress',
  updaterState: 'launcher:updater-state',
} as const;
