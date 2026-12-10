import { createHash, type Hash } from 'node:crypto';
import { createReadStream } from 'node:fs';
import fs from 'node:fs/promises';
import { writeFileAtomic } from './atomicfile';

export class AbortedError extends Error {
  constructor() {
    super('Cancelled');
    this.name = 'AbortedError';
  }
}

export function throwIfAborted(signal?: AbortSignal): void {
  if (signal?.aborted) throw new AbortedError();
}

/**
 * Feeds a file (or its first `limit` bytes) into an existing `Hash` in 1 MiB chunks, never holding more than one chunk
 * in memory. Returns the number of bytes read (used to seed a resumed download's running hash).
 */
export async function hashFileInto(
  hash: Hash,
  file: string,
  opts: { signal?: AbortSignal; onBytes?: (n: number) => void; limit?: number } = {},
): Promise<number> {
  if (opts.limit === 0) return 0;
  const stream = createReadStream(file, {
    highWaterMark: 1024 * 1024,
    ...(opts.limit !== undefined ? { start: 0, end: Math.max(0, opts.limit - 1) } : {}),
  });
  let total = 0;
  try {
    for await (const chunk of stream) {
      throwIfAborted(opts.signal);
      hash.update(chunk as Buffer);
      total += (chunk as Buffer).length;
      opts.onBytes?.((chunk as Buffer).length);
    }
  } finally {
    stream.destroy();
  }
  return total;
}

/** Streamed SHA-256 of a file (lower-case hex). `limit` hashes only the first N bytes (used to resume a download). */
export async function hashFile(
  file: string,
  opts: { signal?: AbortSignal; onBytes?: (n: number) => void; limit?: number } = {},
): Promise<string> {
  const hash = createHash('sha256');
  await hashFileInto(hash, file, opts);
  return hash.digest('hex');
}

export function sha256Hex(data: string | Uint8Array): string {
  return createHash('sha256').update(data).digest('hex');
}

interface CacheFile {
  version: 1;
  roots: Record<string, Record<string, [number, number, string]>>;
}

/**
 * Hash cache keyed by WoW folder, then relative path; an entry is trusted only while the file's mtime and size are
 * unchanged. Same trade-off as the server's manifest_gen.py: content changed with identical mtime+size is not seen
 * until "Verify files".
 */
export class HashCache {
  private data: CacheFile = { version: 1, roots: {} };
  private dirty = false;

  constructor(private readonly file: string | null) {}

  async load(): Promise<void> {
    if (!this.file) return;
    try {
      const parsed = JSON.parse(await fs.readFile(this.file, 'utf8')) as CacheFile;
      if (parsed && parsed.version === 1 && typeof parsed.roots === 'object' && parsed.roots) this.data = parsed;
    } catch {
      this.data = { version: 1, roots: {} };
    }
  }

  get(root: string, rel: string, mtimeMs: number, size: number): string | null {
    const e = this.data.roots[root]?.[rel];
    if (!e) return null;
    return e[0] === Math.floor(mtimeMs) && e[1] === size ? e[2] : null;
  }

  set(root: string, rel: string, mtimeMs: number, size: number, sha256: string): void {
    const bucket = (this.data.roots[root] ??= {});
    bucket[rel] = [Math.floor(mtimeMs), size, sha256];
    this.dirty = true;
  }

  delete(root: string, rel: string): void {
    const bucket = this.data.roots[root];
    if (bucket && rel in bucket) {
      delete bucket[rel];
      this.dirty = true;
    }
  }

  clear(root: string): void {
    if (this.data.roots[root]) {
      delete this.data.roots[root];
      this.dirty = true;
    }
  }

  async save(): Promise<void> {
    if (!this.file || !this.dirty) return;
    this.dirty = false;
    await writeFileAtomic(this.file, JSON.stringify(this.data));
  }
}
