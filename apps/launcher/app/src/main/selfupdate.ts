import { createHash } from 'node:crypto';
import { createReadStream, createWriteStream } from 'node:fs';
import fs from 'node:fs/promises';
import path from 'node:path';
import type { UpdaterState } from '../shared/types';
import { removeQuiet, renameReplace } from './atomicfile';
import { HttpError, isNetworkError } from './errors';
import type { Logger } from './logger';
import { nullLogger } from './logger';
import type { UpdateDecision, VersionInfo } from './updatelogic';
import { decideUpdate, parseVersionJson, updatePaths, verifyDownload } from './updatelogic';

type FetchFn = typeof fetch;

export interface SelfUpdaterOptions {
  currentVersion: string;
  /** Base URL of the server; the feed is `<server>/launcher/version.json`, the exe `<server>/launcher/Launcher.exe`. */
  server: string;
  /** `process.env.PORTABLE_EXECUTABLE_FILE`: the real exe on disk, not the temp unpack dir. Null when not portable. */
  exePath: string | null;
  onState: (s: UpdaterState) => void;
  /** Starts the new exe detached; resolves once it has spawned, rejects when it cannot. */
  relaunch: (exePath: string) => Promise<void>;
  /** Started right after an update: do not check again this run (guards against a feed/exe version mismatch loop). */
  justUpdated?: boolean;
  fetchImpl?: FetchFn;
  logger?: Logger;
  stallTimeoutMs?: number;
  /** Minimum gap between download-progress notifications (default 100 ms; 0 = every chunk). */
  progressIntervalMs?: number;
}

/** Checks whether a directory accepts new files by creating and deleting a probe file. */
export async function probeWritable(dir: string): Promise<boolean> {
  const probe = path.join(dir, `.launcher-write-test-${process.pid}-${Date.now()}`);
  try {
    await fs.writeFile(probe, '');
    await fs.rm(probe, { force: true });
    return true;
  } catch {
    return false;
  }
}

async function sha256OfFile(file: string): Promise<string> {
  const hash = createHash('sha256');
  const stream = createReadStream(file);
  for await (const chunk of stream) hash.update(chunk as Buffer);
  return hash.digest('hex');
}

export class SelfUpdater {
  private state: UpdaterState;
  private readonly log: Logger;
  private readonly fetchImpl: FetchFn;
  private ready: VersionInfo | null = null;
  private busy = false;
  private lastProgressEmit = 0;

  constructor(private readonly opts: SelfUpdaterOptions) {
    this.log = opts.logger ?? nullLogger;
    this.fetchImpl = opts.fetchImpl ?? fetch;
    this.state = {
      phase: 'idle',
      currentVersion: opts.currentVersion,
      newVersion: null,
      progress: null,
      message: null,
    };
  }

  getState(): UpdaterState {
    return this.state;
  }

  private set(patch: Partial<UpdaterState>): void {
    this.state = { ...this.state, ...patch };
    this.opts.onState(this.state);
  }

  /** Download progress: always recorded, but pushed to the window at most every `progressIntervalMs`. */
  private setProgress(progress: number): void {
    this.state = { ...this.state, progress };
    const t = Date.now();
    if (t - this.lastProgressEmit < (this.opts.progressIntervalMs ?? 100)) return;
    this.lastProgressEmit = t;
    this.opts.onState(this.state);
  }

  /** Deletes the `.old` exe a previous update left behind. The old process may still be exiting, so retry a while. */
  async cleanupOld(attempts = 10, delayMs = 1000): Promise<void> {
    if (!this.opts.exePath) return;
    const { oldPath } = updatePaths(this.opts.exePath);
    for (let i = 0; i < attempts; i++) {
      try {
        await fs.rm(oldPath, { force: true });
        return;
      } catch {
        await new Promise((r) => setTimeout(r, delayMs));
      }
    }
    this.log.warn(`could not delete ${oldPath}`);
  }

  /** Looks at the feed and, when a newer exe is offered and the folder is writable, downloads and verifies it. */
  async check(): Promise<UpdaterState> {
    if (this.busy) return this.state;
    this.busy = true;
    try {
      return await this.checkInner();
    } finally {
      this.busy = false;
    }
  }

  private async checkInner(): Promise<UpdaterState> {
    const { exePath } = this.opts;
    // Cheap decisions first: no network when this is not the portable exe.
    const pre = decideUpdate({
      current: this.opts.currentVersion,
      info: null,
      portableFile: exePath,
      writable: null,
      justUpdated: this.opts.justUpdated ?? false,
    });
    if (pre.action === 'none' && (pre.reason === 'unpackaged' || pre.reason === 'skipped-after-update')) {
      this.set({ phase: 'idle', message: null });
      return this.state;
    }

    this.set({ phase: 'checking', message: null, progress: null });
    let info: VersionInfo;
    try {
      info = await this.fetchFeed();
    } catch (e) {
      // The feed is optional infrastructure: never bother the player with it.
      this.log.warn('update check failed', e);
      this.set({ phase: 'idle', message: null });
      return this.state;
    }

    const folder = exePath ? path.dirname(exePath) : null;
    const probe = async () => (folder ? probeWritable(folder) : false);
    let decision: UpdateDecision = decideUpdate({
      current: this.opts.currentVersion,
      info,
      portableFile: exePath,
      writable: null,
    });
    if (decision.action === 'update') {
      decision = decideUpdate({
        current: this.opts.currentVersion,
        info,
        portableFile: exePath,
        writable: await probe(),
      });
    }

    switch (decision.action) {
      case 'none':
        this.set({ phase: 'uptodate', message: null });
        return this.state;
      case 'unavailable':
        this.set({
          phase: 'unavailable',
          newVersion: decision.version,
          message:
            `Version ${decision.version} is available, but the launcher cannot replace itself in ${folder}. ` +
            'Move it to a folder you can write to, or download the new version by hand.',
        });
        return this.state;
      case 'update':
        try {
          await this.download(decision.info);
          this.ready = decision.info;
          this.set({ phase: 'ready', newVersion: decision.info.version, progress: 1, message: null });
        } catch (e) {
          this.log.error('update download failed', e);
          this.set({
            phase: 'error',
            message: 'The launcher update could not be downloaded. It will try again next time you start.',
          });
        }
        return this.state;
    }
  }

  private async fetchFeed(): Promise<VersionInfo> {
    const res = await this.fetchImpl(`${this.opts.server}/launcher/version.json`, {
      headers: { Accept: 'application/json' },
      redirect: 'error',
      signal: AbortSignal.timeout(15000),
    });
    if (!res.ok) throw new HttpError(res.status, `version.json answered ${res.status}`);
    const text = await res.text();
    if (text.length > 4096) throw new HttpError(502, 'version.json is unreasonably large');
    return parseVersionJson(text);
  }

  /** Downloads Launcher.exe to `<exe>.new`, verifying size and SHA-256. A bad file is deleted, never kept. */
  private async download(info: VersionInfo): Promise<void> {
    const exePath = this.opts.exePath;
    if (!exePath) throw new Error('not a portable run');
    const { newPath } = updatePaths(exePath);
    this.set({ phase: 'downloading', newVersion: info.version, progress: 0, message: null });

    // A complete, verified .new from an earlier run can be reused as is.
    const existing = await fs.stat(newPath).catch(() => null);
    if (existing) {
      if (
        existing.size === info.size &&
        verifyDownload({ size: existing.size, sha256: await sha256OfFile(newPath) }, info) === null
      ) {
        this.log.info('reusing verified Launcher.exe.new');
        return;
      }
      await removeQuiet(newPath);
    }

    const stall = this.opts.stallTimeoutMs ?? 30000;
    const ctrl = new AbortController();
    let timer: NodeJS.Timeout | undefined;
    const arm = () => {
      clearTimeout(timer);
      timer = setTimeout(() => ctrl.abort(), stall);
    };
    arm();
    const hash = createHash('sha256');
    let received = 0;
    let out: ReturnType<typeof createWriteStream> | null = null;
    try {
      const res = await this.fetchImpl(`${this.opts.server}/launcher/Launcher.exe`, {
        headers: { 'Accept-Encoding': 'identity' },
        redirect: 'error',
        signal: ctrl.signal,
      });
      if (!res.ok || !res.body) throw new HttpError(res.status, `Launcher.exe answered ${res.status}`);
      out = createWriteStream(newPath, { flags: 'w' });
      const writer = out;
      const writeError = new Promise<never>((_, reject) => writer.once('error', reject));
      writeError.catch(() => undefined);
      const reader = res.body.getReader();
      try {
        for (;;) {
          const { done, value } = await Promise.race([reader.read(), writeError]);
          if (done) break;
          arm();
          received += value.length;
          if (received > info.size) throw new Error('update is larger than announced');
          hash.update(value);
          if (!writer.write(value)) await Promise.race([new Promise<void>((r) => writer.once('drain', r)), writeError]);
          this.setProgress(received / info.size);
        }
      } finally {
        reader.releaseLock();
      }
      await Promise.race([new Promise<void>((r) => writer.end(r)), writeError]);
    } catch (e) {
      out?.destroy();
      await removeQuiet(newPath);
      throw isNetworkError(e) || ctrl.signal.aborted ? new Error('update download interrupted') : e;
    } finally {
      clearTimeout(timer);
    }
    const bad = verifyDownload({ size: received, sha256: hash.digest('hex') }, info);
    if (bad) {
      await removeQuiet(newPath);
      throw new Error(`downloaded update rejected: ${bad}`);
    }
  }

  /**
   * Swaps the verified `.new` in and starts it: rename the running exe to `.old` (Windows allows renaming a running
   * exe, not overwriting it), move `.new` into place, relaunch. Any failure rolls the rename back so the player is
   * left with a working launcher.
   */
  async install(): Promise<void> {
    const exePath = this.opts.exePath;
    if (!exePath || !this.ready || this.state.phase !== 'ready') throw new Error('No update is ready to install.');
    const { newPath, oldPath } = updatePaths(exePath);
    // Re-verify right before the swap: the file sat on disk since the download.
    const st = await fs.stat(newPath).catch(() => null);
    const bad = st ? verifyDownload({ size: st.size, sha256: await sha256OfFile(newPath) }, this.ready) : 'missing';
    if (bad) {
      await removeQuiet(newPath);
      this.ready = null;
      this.set({ phase: 'error', message: 'The downloaded update failed verification and was discarded.' });
      throw new Error('The downloaded update failed verification.');
    }

    // The new file keeps the permissions of the exe it replaces (matters on POSIX dev boxes; harmless on Windows).
    const mode = await fs.stat(exePath).then((x) => x.mode & 0o777);
    await fs.chmod(newPath, mode).catch(() => undefined);

    await removeQuiet(oldPath);
    await renameReplace(exePath, oldPath);
    try {
      await renameReplace(newPath, exePath);
    } catch (e) {
      await renameReplace(oldPath, exePath).catch((e2) => this.log.error('rollback failed', e2));
      throw e;
    }
    try {
      await this.opts.relaunch(exePath);
    } catch (e) {
      // New exe will not start: put the old one back so the next manual start still works.
      this.log.error('relaunch failed, rolling back', e);
      await renameReplace(exePath, newPath).catch(() => undefined);
      await renameReplace(oldPath, exePath).catch((e2) => this.log.error('rollback failed', e2));
      throw e;
    }
  }
}
