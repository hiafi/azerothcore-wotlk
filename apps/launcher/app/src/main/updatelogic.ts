// Pure decision logic for the self-update. No I/O here so every branch can be unit-tested.

export interface VersionInfo {
  version: string;
  sha256: string;
  size: number;
}

export class UpdateFeedError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'UpdateFeedError';
  }
}

const MAX_EXE_SIZE = 1024 * 1024 * 1024; // 1 GiB: refuse absurd feeds before downloading anything

/** Parses `{version, sha256, size}` from the feed; throws UpdateFeedError on anything malformed. */
export function parseVersionJson(text: string): VersionInfo {
  let raw: unknown;
  try {
    raw = JSON.parse(text);
  } catch {
    throw new UpdateFeedError('version.json is not valid JSON');
  }
  const o = (raw && typeof raw === 'object' ? raw : {}) as Record<string, unknown>;
  const version = o['version'];
  const sha256 = o['sha256'];
  const size = o['size'];
  if (typeof version !== 'string' || parseVersion(version) === null) throw new UpdateFeedError('bad version');
  if (typeof sha256 !== 'string' || !/^[0-9a-f]{64}$/i.test(sha256)) throw new UpdateFeedError('bad sha256');
  if (typeof size !== 'number' || !Number.isSafeInteger(size) || size <= 0 || size > MAX_EXE_SIZE) {
    throw new UpdateFeedError('bad size');
  }
  return { version, sha256: sha256.toLowerCase(), size };
}

/** `1.2.3` (1 to 4 numeric parts). Pre-release suffixes are not used by this project and are rejected. */
export function parseVersion(v: string): number[] | null {
  if (!/^\d+(\.\d+){0,3}$/.test(v.trim())) return null;
  return v
    .trim()
    .split('.')
    .map((p) => Number(p));
}

export function compareVersions(a: string, b: string): -1 | 0 | 1 {
  const pa = parseVersion(a);
  const pb = parseVersion(b);
  if (!pa || !pb) throw new UpdateFeedError('cannot compare versions');
  const n = Math.max(pa.length, pb.length);
  for (let i = 0; i < n; i++) {
    const x = pa[i] ?? 0;
    const y = pb[i] ?? 0;
    if (x !== y) return x < y ? -1 : 1;
  }
  return 0;
}

export type UpdateDecision =
  | { action: 'none'; reason: 'unpackaged' | 'up-to-date' | 'remote-older' | 'skipped-after-update' }
  | { action: 'unavailable'; reason: 'not-writable'; version: string }
  | { action: 'update'; info: VersionInfo };

/**
 * Whether to update. `portableFile` is `process.env.PORTABLE_EXECUTABLE_FILE` (null when not running as the portable
 * exe: dev runs, unpacked builds). `writable` is the result of probing the exe's folder, or null when not probed yet.
 * An update that is only offered (never forced), a downgrade, or the same version does nothing.
 */
export function decideUpdate(input: {
  current: string;
  info: VersionInfo | null;
  portableFile: string | null;
  writable: boolean | null;
  justUpdated?: boolean;
}): UpdateDecision {
  if (!input.portableFile) return { action: 'none', reason: 'unpackaged' };
  if (input.justUpdated) return { action: 'none', reason: 'skipped-after-update' };
  if (!input.info) return { action: 'none', reason: 'up-to-date' };
  const cmp = compareVersions(input.info.version, input.current);
  if (cmp === 0) return { action: 'none', reason: 'up-to-date' };
  if (cmp < 0) return { action: 'none', reason: 'remote-older' };
  if (input.writable === false) return { action: 'unavailable', reason: 'not-writable', version: input.info.version };
  return { action: 'update', info: input.info };
}

/** Checks a finished download against the feed. Returns an error message, or null when it matches. */
export function verifyDownload(actual: { size: number; sha256: string }, expected: VersionInfo): string | null {
  if (actual.size !== expected.size) return `size mismatch (${actual.size} != ${expected.size})`;
  if (actual.sha256.toLowerCase() !== expected.sha256) return 'hash mismatch';
  return null;
}

export function updatePaths(exePath: string): { newPath: string; oldPath: string } {
  return { newPath: `${exePath}.new`, oldPath: `${exePath}.old` };
}
