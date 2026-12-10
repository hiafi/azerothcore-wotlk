import path from 'node:path';

const RESERVED_NAMES = new Set([
  'CON',
  'PRN',
  'AUX',
  'NUL',
  ...Array.from({ length: 9 }, (_, i) => `COM${i + 1}`),
  ...Array.from({ length: 9 }, (_, i) => `LPT${i + 1}`),
]);

const MAX_PATH_LEN = 400;
const MAX_SEGMENT_LEN = 255;
// Suffixes the patcher uses for its own bookkeeping files; a manifest must not be able to name them.
const RESERVED_SUFFIXES = ['.part', '.part.json'];

export class UnsafePathError extends Error {
  constructor(
    public readonly rawPath: string,
    reason: string,
  ) {
    super(`Unsafe path in manifest (${reason}): ${JSON.stringify(rawPath.slice(0, 120))}`);
    this.name = 'UnsafePathError';
  }
}

/**
 * Validates a manifest path and returns it unchanged (forward-slash, relative, plain). Throws UnsafePathError for
 * anything that could escape the WoW folder or hit a Windows special name (absolute, drive letter, UNC, backslash,
 * `.`/`..`, empty segment, `:` (NTFS streams), reserved device names, trailing dot/space, control characters).
 */
export function sanitizeManifestPath(raw: string): string {
  if (raw.length === 0) throw new UnsafePathError(raw, 'empty');
  if (raw.length > MAX_PATH_LEN) throw new UnsafePathError(raw, 'too long');
  // eslint-disable-next-line no-control-regex
  if (/[\u0000-\u001f\u007f]/.test(raw)) throw new UnsafePathError(raw, 'control character');
  if (raw.includes('\\')) throw new UnsafePathError(raw, 'backslash');
  if (raw.includes(':')) throw new UnsafePathError(raw, 'colon');
  if (/[<>"?*|]/.test(raw)) throw new UnsafePathError(raw, 'reserved character');
  if (raw.startsWith('/')) throw new UnsafePathError(raw, 'absolute');
  const lower = raw.toLowerCase();
  for (const suffix of RESERVED_SUFFIXES) {
    if (lower.endsWith(suffix)) throw new UnsafePathError(raw, 'reserved suffix');
  }
  for (const segment of raw.split('/')) {
    if (segment === '') throw new UnsafePathError(raw, 'empty segment');
    if (segment === '.' || segment === '..') throw new UnsafePathError(raw, 'dot segment');
    if (segment.length > MAX_SEGMENT_LEN) throw new UnsafePathError(raw, 'segment too long');
    if (/[. ]$/.test(segment)) throw new UnsafePathError(raw, 'trailing dot or space');
    const stem = (segment.split('.')[0] ?? '').toUpperCase();
    if (RESERVED_NAMES.has(stem)) throw new UnsafePathError(raw, 'reserved device name');
  }
  return raw;
}

/** Joins a (sanitised) manifest path under root and re-checks containment. */
export function resolveInside(root: string, rel: string): string {
  const base = path.resolve(root);
  const full = path.resolve(base, ...rel.split('/'));
  const withSep = base.endsWith(path.sep) ? base : base + path.sep;
  if (full !== base && !full.startsWith(withSep)) throw new UnsafePathError(rel, 'escapes the game folder');
  if (full === base) throw new UnsafePathError(rel, 'is the game folder itself');
  return full;
}

/** URL path for a manifest path: each segment percent-encoded, joined with '/'. */
export function toUrlPath(rel: string): string {
  return rel.split('/').map(encodeURIComponent).join('/');
}
