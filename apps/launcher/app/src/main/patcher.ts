import { createHash } from 'node:crypto';
import { createWriteStream } from 'node:fs';
import fs from 'node:fs/promises';
import path from 'node:path';
import type { FileProgress, PatchPhase, PatchProgress } from '../shared/types';
import { removeQuiet, renameReplace } from './atomicfile';
import { HttpError, SessionExpiredError, isNetworkError } from './errors';
import type { HashCache } from './hashing';
import { AbortedError, hashFile, hashFileInto, throwIfAborted } from './hashing';
import type { Logger } from './logger';
import { nullLogger } from './logger';
import type { ManifestEntry } from './manifest';
import { parseManifest } from './manifest';
import { resolveInside, toUrlPath } from './pathsafe';
import { decideResume, parseContentRange, parseSidecar } from './resume';

type FetchFn = typeof fetch;

export interface PatcherOptions {
  /** Base URL of the patch server, no trailing slash. */
  server: string;
  getToken: () => string | null;
  /** The WoW folder. */
  root: string;
  cache: HashCache;
  onProgress: (p: PatchProgress) => void;
  signal: AbortSignal;
  logger?: Logger;
  fetchImpl?: FetchFn;
  concurrency?: number;
  attempts?: number;
  /** Delay before retry n (ms); tests shrink it. */
  backoffMs?: (attempt: number) => number;
  stallTimeoutMs?: number;
  progressIntervalMs?: number;
}

export interface ScanResult {
  checked: number;
  pending: ManifestEntry[];
  pendingBytes: number;
}

export interface DownloadResult {
  updated: number;
  failed: { path: string; message: string }[];
}

const emptyProgress = (phase: PatchPhase, message: string): PatchProgress => ({
  phase,
  message,
  fileIndex: 0,
  fileCount: 0,
  bytesDone: 0,
  bytesTotal: 0,
  bytesPerSecond: 0,
  etaSeconds: null,
  files: [],
});

export class Patcher {
  private readonly log: Logger;
  private readonly fetchImpl: FetchFn;
  private readonly interval: number;
  private lastEmit = 0;
  private progress: PatchProgress = emptyProgress('idle', '');
  private speedSamples: { t: number; bytes: number }[] = [];

  constructor(private readonly opts: PatcherOptions) {
    this.log = opts.logger ?? nullLogger;
    this.fetchImpl = opts.fetchImpl ?? fetch;
    this.interval = opts.progressIntervalMs ?? 100;
  }

  // ---- progress -----------------------------------------------------------------------------------------------

  private emit(patch: Partial<PatchProgress>, force = false): void {
    this.progress = { ...this.progress, ...patch };
    const now = Date.now();
    if (!force && now - this.lastEmit < this.interval) return;
    this.lastEmit = now;
    this.opts.onProgress(this.progress);
  }

  private setPhase(phase: PatchPhase, message: string): void {
    this.speedSamples = [];
    this.emit(emptyProgress(phase, message), true);
  }

  private updateSpeed(bytesDone: number, bytesTotal: number): { bytesPerSecond: number; etaSeconds: number | null } {
    const now = Date.now();
    this.speedSamples.push({ t: now, bytes: bytesDone });
    while (this.speedSamples.length > 2 && now - (this.speedSamples[0]?.t ?? now) > 5000) this.speedSamples.shift();
    const first = this.speedSamples[0];
    if (!first || now - first.t < 500) return { bytesPerSecond: this.progress.bytesPerSecond, etaSeconds: null };
    const bps = Math.max(0, (bytesDone - first.bytes) / ((now - first.t) / 1000));
    const eta = bps > 1 ? Math.max(0, Math.round((bytesTotal - bytesDone) / bps)) : null;
    return { bytesPerSecond: bps, etaSeconds: eta };
  }

  // ---- manifest -----------------------------------------------------------------------------------------------

  private authHeaders(): Record<string, string> {
    const token = this.opts.getToken();
    return token ? { Authorization: `Bearer ${token}` } : {};
  }

  private failIfAuth(status: number): void {
    if (status === 401 || status === 403) throw new SessionExpiredError();
  }

  async fetchManifest(): Promise<ManifestEntry[]> {
    this.setPhase('manifest', 'Checking for updates...');
    throwIfAborted(this.opts.signal);
    const res = await this.fetchImpl(`${this.opts.server}/manifest.txt`, {
      headers: { ...this.authHeaders(), 'Accept-Encoding': 'identity' },
      redirect: 'error',
      signal: AbortSignal.any([this.opts.signal, AbortSignal.timeout(30000)]),
    });
    this.failIfAuth(res.status);
    if (!res.ok) throw new HttpError(res.status, `The patch server answered ${res.status} for the file list.`);
    const text = await res.text();
    if (text.length > 64 * 1024 * 1024) throw new HttpError(502, 'The file list is unreasonably large.');
    const entries = parseManifest(text);
    this.log.info(`manifest: ${entries.length} files`);
    return entries;
  }

  // ---- local scan ---------------------------------------------------------------------------------------------

  /**
   * Decides which manifest files are missing or different. A size mismatch is stale without hashing; a size match is
   * hashed (or answered from the cache when mtime+size are unchanged). `verify` ignores the cache.
   */
  async scan(entries: ManifestEntry[], opts: { verify: boolean }): Promise<ScanResult> {
    const { root, cache, signal } = this.opts;
    this.setPhase('hashing', 'Checking your files...');
    const pending: ManifestEntry[] = [];
    const toHash: { entry: ManifestEntry; full: string; mtimeMs: number }[] = [];
    let hashBytes = 0;
    let i = 0;
    for (const entry of entries) {
      throwIfAborted(signal);
      i++;
      const full = resolveInside(root, entry.path);
      let st;
      try {
        st = await fs.stat(full);
      } catch (e) {
        if ((e as NodeJS.ErrnoException).code === 'ENOENT' || (e as NodeJS.ErrnoException).code === 'ENOTDIR') {
          pending.push(entry);
          continue;
        }
        throw e;
      }
      if (!st.isFile() || st.size !== entry.size) {
        pending.push(entry);
        continue;
      }
      const cached = opts.verify ? null : cache.get(root, entry.path, st.mtimeMs, st.size);
      if (cached !== null) {
        if (cached !== entry.sha256) pending.push(entry);
        continue;
      }
      toHash.push({ entry, full, mtimeMs: st.mtimeMs });
      hashBytes += st.size;
      if (i % 200 === 0) this.emit({ fileIndex: i, fileCount: entries.length });
    }

    let done = 0;
    let hashed = 0;
    this.emit({ fileIndex: 0, fileCount: toHash.length, bytesDone: 0, bytesTotal: hashBytes }, true);
    for (const item of toHash) {
      throwIfAborted(signal);
      const sha = await hashFile(item.full, {
        signal,
        onBytes: (n) => {
          done += n;
          this.emit({ bytesDone: done });
        },
      });
      hashed++;
      this.emit({ fileIndex: hashed, message: `Checking ${item.entry.path}` });
      if (sha === item.entry.sha256) {
        // Re-stat: only cache against the stamp the hash was computed for.
        const st = await fs.stat(item.full).catch(() => null);
        if (st && st.size === item.entry.size && Math.floor(st.mtimeMs) === Math.floor(item.mtimeMs)) {
          cache.set(root, item.entry.path, st.mtimeMs, st.size, sha);
        }
      } else {
        cache.delete(root, item.entry.path);
        pending.push(item.entry);
      }
    }
    await cache.save().catch((e) => this.log.warn('hash cache save failed', e));
    const pendingBytes = pending.reduce((n, e) => n + e.size, 0);
    this.log.info(`scan: ${entries.length} checked, ${pending.length} pending (${pendingBytes} bytes)`);
    return { checked: entries.length, pending, pendingBytes };
  }

  // ---- download -----------------------------------------------------------------------------------------------

  async download(pending: ManifestEntry[]): Promise<DownloadResult> {
    const total = pending.reduce((n, e) => n + e.size, 0);
    this.setPhase('downloading', 'Downloading updates...');
    this.emit({ fileCount: pending.length, fileIndex: 0, bytesTotal: total, bytesDone: 0 }, true);

    const active = new Map<string, FileProgress>();
    let bytesDone = 0;
    let filesDone = 0;
    const result: DownloadResult = { updated: 0, failed: [] };
    const queue = [...pending];
    const publish = (force = false) => {
      const speed = this.updateSpeed(bytesDone, total);
      this.emit(
        {
          bytesDone,
          bytesTotal: total,
          fileIndex: filesDone,
          fileCount: pending.length,
          files: [...active.values()].slice(0, 2),
          ...speed,
        },
        force,
      );
    };

    const worker = async () => {
      for (;;) {
        throwIfAborted(this.opts.signal);
        const entry = queue.shift();
        if (!entry) return;
        const fp: FileProgress = { path: entry.path, done: 0, total: entry.size };
        active.set(entry.path, fp);
        let counted = 0;
        try {
          await this.downloadOne(entry, (absolute) => {
            const delta = absolute - counted;
            counted = absolute;
            bytesDone += delta;
            fp.done = absolute;
            publish();
          });
          result.updated++;
        } catch (e) {
          if (e instanceof AbortedError || e instanceof SessionExpiredError) throw e;
          this.log.error(`download failed: ${entry.path}`, e);
          result.failed.push({ path: entry.path, message: (e as Error).message });
          bytesDone += entry.size - counted; // keep the total bar moving
        } finally {
          active.delete(entry.path);
          filesDone++;
          publish(true);
        }
      }
    };
    const n = Math.max(1, Math.min(this.opts.concurrency ?? 2, pending.length));
    const workers = Array.from({ length: n }, () => worker());
    try {
      await Promise.all(workers);
    } catch (e) {
      queue.length = 0; // stop the other workers picking up more
      await Promise.allSettled(workers);
      throw e;
    }
    await this.opts.cache.save().catch((e) => this.log.warn('hash cache save failed', e));
    return result;
  }

  private async downloadOne(entry: ManifestEntry, onBytes: (absoluteDone: number) => void): Promise<void> {
    const attempts = this.opts.attempts ?? 4;
    const backoff = this.opts.backoffMs ?? ((n: number) => Math.round(500 * 2 ** n * (0.75 + Math.random() * 0.5)));
    let lastErr: unknown;
    for (let attempt = 0; attempt < attempts; attempt++) {
      throwIfAborted(this.opts.signal);
      try {
        await this.attemptDownload(entry, onBytes);
        return;
      } catch (e) {
        lastErr = e;
        if (e instanceof AbortedError || e instanceof SessionExpiredError) throw e;
        if (this.opts.signal.aborted) throw new AbortedError();
        if (!isRetryable(e)) throw e;
        this.log.warn(`download attempt ${attempt + 1}/${attempts} failed for ${entry.path}: ${(e as Error).message}`);
        if (attempt < attempts - 1) await sleep(backoff(attempt), this.opts.signal);
      }
    }
    throw lastErr;
  }

  private async attemptDownload(entry: ManifestEntry, onBytes: (absoluteDone: number) => void): Promise<void> {
    const { root, cache } = this.opts;
    const target = resolveInside(root, entry.path);
    const part = `${target}.part`;
    const sidecarPath = `${target}.part.json`;
    await fs.mkdir(path.dirname(target), { recursive: true });

    const partStat = await fs.stat(part).catch(() => null);
    const sidecar = await fs
      .readFile(sidecarPath, 'utf8')
      .then(parseSidecar)
      .catch(() => null);
    const decision = decideResume(partStat?.isFile() ? partStat.size : null, sidecar, entry);

    const hash = createHash('sha256');
    let offset = 0;
    if (decision.kind === 'fresh') {
      await removeQuiet(part);
      await fs.writeFile(sidecarPath, JSON.stringify({ sha256: entry.sha256, size: entry.size }));
    } else {
      // Re-hash the kept prefix (streamed, so a multi-GB .part never sits in memory) so the final SHA-256 is computed
      // in a single pass.
      offset = await hashFileInto(hash, part, { signal: this.opts.signal });
    }

    if (decision.kind !== 'verify') {
      onBytes(offset);
      offset = await this.fetchInto(entry, part, offset, hash, onBytes);
    } else {
      onBytes(offset);
    }

    if (offset !== entry.size) {
      await removeQuiet(part);
      await removeQuiet(sidecarPath);
      throw new RetryableError(`size mismatch for ${entry.path} (${offset} != ${entry.size})`);
    }
    const got = hash.digest('hex');
    if (got !== entry.sha256) {
      await removeQuiet(part);
      await removeQuiet(sidecarPath);
      throw new RetryableError(`hash mismatch for ${entry.path}`);
    }
    await renameReplace(part, target);
    await removeQuiet(sidecarPath);
    const st = await fs.stat(target);
    cache.set(root, entry.path, st.mtimeMs, st.size, entry.sha256);
  }

  /** Streams the file (or its tail) into `part`; returns the total bytes now on disk. */
  private async fetchInto(
    entry: ManifestEntry,
    part: string,
    startOffset: number,
    hash: ReturnType<typeof createHash>,
    onBytes: (absoluteDone: number) => void,
  ): Promise<number> {
    const url = `${this.opts.server}/${toUrlPath(entry.path)}`;
    const stall = this.opts.stallTimeoutMs ?? 30000;
    const ctrl = new AbortController();
    const onAbort = () => ctrl.abort();
    this.opts.signal.addEventListener('abort', onAbort, { once: true });
    let timer: NodeJS.Timeout | undefined;
    let stalled = false;
    const arm = () => {
      clearTimeout(timer);
      timer = setTimeout(() => {
        stalled = true;
        ctrl.abort();
      }, stall);
    };
    arm();

    let out: ReturnType<typeof createWriteStream> | null = null;
    try {
      const headers: Record<string, string> = { ...this.authHeaders(), 'Accept-Encoding': 'identity' };
      if (startOffset > 0) headers['Range'] = `bytes=${startOffset}-`;
      const res = await this.fetchImpl(url, { headers, redirect: 'error', signal: ctrl.signal });
      this.failIfAuth(res.status);

      let offset = startOffset;
      if (res.status === 416) {
        // Our partial is unusable (server file changed or shrank): start over.
        await res.body?.cancel().catch(() => undefined);
        await removeQuiet(part);
        throw new RetryableError('server rejected the resume range; restarting');
      }
      if (res.status === 206) {
        const cr = parseContentRange(res.headers.get('content-range'));
        if (startOffset === 0 || !cr || cr.start !== startOffset || (cr.total !== null && cr.total !== entry.size)) {
          await res.body?.cancel().catch(() => undefined);
          await removeQuiet(part);
          throw new RetryableError('server sent an unexpected byte range; restarting');
        }
      } else if (res.status === 200) {
        if (startOffset > 0) {
          // The server ignored Range and is sending the whole file: drop the partial and retry from zero.
          await res.body?.cancel().catch(() => undefined);
          await removeQuiet(part);
          throw new RetryableError('server ignored the Range header; restarting from zero');
        }
      } else {
        await res.body?.cancel().catch(() => undefined);
        throw new HttpError(res.status, `The patch server answered ${res.status} for ${entry.path}.`);
      }
      if (!res.body) throw new HttpError(502, `Empty response for ${entry.path}.`);

      out = createWriteStream(part, { flags: offset > 0 ? 'a' : 'w' });
      const writer = out;
      const writeError = new Promise<never>((_, reject) => writer.once('error', reject));
      writeError.catch(() => undefined);
      const reader = res.body.getReader();
      try {
        for (;;) {
          const { done, value } = await Promise.race([reader.read(), writeError]);
          if (done) break;
          arm();
          hash.update(value);
          offset += value.length;
          if (offset > entry.size) throw new RetryableError(`server sent more data than expected for ${entry.path}`);
          if (!writer.write(value)) {
            await Promise.race([new Promise<void>((r) => writer.once('drain', r)), writeError]);
          }
          onBytes(offset);
        }
      } finally {
        reader.releaseLock();
      }
      await Promise.race([new Promise<void>((r) => writer.end(r)), writeError]);
      return offset;
    } catch (e) {
      if (stalled) throw new RetryableError(`download stalled (no data for ${Math.round(stall / 1000)} s)`);
      if (this.opts.signal.aborted) throw new AbortedError();
      throw e;
    } finally {
      clearTimeout(timer);
      this.opts.signal.removeEventListener('abort', onAbort);
      if (out && !out.destroyed) out.destroy();
    }
  }
}

class RetryableError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'RetryableError';
  }
}

function isRetryable(e: unknown): boolean {
  if (e instanceof RetryableError) return true;
  if (e instanceof HttpError) return e.status === 408 || e.status === 429 || e.status >= 500;
  if (isNetworkError(e)) return true;
  const code = (e as NodeJS.ErrnoException)?.code;
  // Disk problems will not fix themselves in a few seconds.
  return !code;
}

function sleep(ms: number, signal: AbortSignal): Promise<void> {
  return new Promise((resolve, reject) => {
    if (signal.aborted) return reject(new AbortedError());
    const t = setTimeout(() => {
      signal.removeEventListener('abort', onAbort);
      resolve();
    }, ms);
    const onAbort = () => {
      clearTimeout(t);
      reject(new AbortedError());
    };
    signal.addEventListener('abort', onAbort, { once: true });
  });
}
