import { sanitizeManifestPath } from './pathsafe';

export interface ManifestEntry {
  path: string;
  sha256: string;
  size: number;
}

export class ManifestError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'ManifestError';
  }
}

const SHA256_RE = /^[0-9a-f]{64}$/i;
const MAX_SIZE = 64 * 1024 ** 3; // far above anything the client uses; guards against absurd values

/** Entries the client never installs: the self-update feed lives in patch-root/launcher/, plus the manifest itself. */
export function isIgnoredEntry(p: string): boolean {
  const lower = p.toLowerCase();
  return lower.startsWith('launcher/') || lower === 'manifest.txt';
}

/**
 * Parses `path|sha256|size` lines. The line is split from the right (the last two fields have a fixed format), so a
 * path with spaces is fine; a `|` left in the path part is rejected by the path check. One bad line rejects the whole
 * manifest before anything touches the disk.
 */
export function parseManifest(text: string): ManifestEntry[] {
  const entries: ManifestEntry[] = [];
  const seen = new Set<string>();
  const lines = text.split(/\r?\n/);
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i] ?? '';
    if (line.trim() === '') continue;
    const where = `manifest line ${i + 1}`;
    const lastBar = line.lastIndexOf('|');
    const prevBar = lastBar > 0 ? line.lastIndexOf('|', lastBar - 1) : -1;
    if (lastBar < 0 || prevBar < 0) throw new ManifestError(`${where}: expected path|sha256|size`);
    const rawPath = line.slice(0, prevBar);
    const sha = line.slice(prevBar + 1, lastBar).trim();
    const sizeText = line.slice(lastBar + 1).trim();
    if (!SHA256_RE.test(sha)) throw new ManifestError(`${where}: bad sha256`);
    if (!/^\d{1,15}$/.test(sizeText)) throw new ManifestError(`${where}: bad size`);
    const size = Number(sizeText);
    if (!Number.isSafeInteger(size) || size > MAX_SIZE) throw new ManifestError(`${where}: bad size`);
    let p: string;
    try {
      p = sanitizeManifestPath(rawPath);
    } catch (e) {
      throw new ManifestError(`${where}: ${(e as Error).message}`);
    }
    const key = p.toLowerCase();
    if (seen.has(key)) throw new ManifestError(`${where}: duplicate path ${JSON.stringify(p)}`);
    seen.add(key);
    if (isIgnoredEntry(p)) continue;
    entries.push({ path: p, sha256: sha.toLowerCase(), size });
  }
  return entries;
}
