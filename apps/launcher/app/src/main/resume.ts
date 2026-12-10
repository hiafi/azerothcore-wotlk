import type { ManifestEntry } from './manifest';

export interface PartSidecar {
  sha256: string;
  size: number;
}

export type ResumeDecision =
  | { kind: 'fresh' }
  | { kind: 'resume'; offset: number }
  /** The .part is already full size: verify it instead of downloading. */
  | { kind: 'verify'; offset: number };

/**
 * Decides what to do with a leftover `<file>.part`. It is trusted only when its sidecar names exactly this manifest
 * entry (sha256 + size), so a partial download of an older version is never continued into a newer one.
 */
export function decideResume(
  partSize: number | null,
  sidecar: PartSidecar | null,
  entry: Pick<ManifestEntry, 'sha256' | 'size'>,
): ResumeDecision {
  if (partSize === null || partSize <= 0 || !sidecar) return { kind: 'fresh' };
  if (sidecar.sha256 !== entry.sha256.toLowerCase() || sidecar.size !== entry.size) return { kind: 'fresh' };
  if (partSize > entry.size) return { kind: 'fresh' };
  if (partSize === entry.size) return { kind: 'verify', offset: partSize };
  return { kind: 'resume', offset: partSize };
}

export function parseSidecar(text: string): PartSidecar | null {
  try {
    const v = JSON.parse(text) as Partial<PartSidecar>;
    if (typeof v.sha256 === 'string' && typeof v.size === 'number') {
      return { sha256: v.sha256.toLowerCase(), size: v.size };
    }
  } catch {
    // fall through
  }
  return null;
}

export interface ContentRange {
  start: number;
  end: number;
  total: number | null;
}

/** Parses `Content-Range: bytes 100-199/1000` (total may be `*`). */
export function parseContentRange(header: string | null): ContentRange | null {
  if (!header) return null;
  const m = /^bytes\s+(\d+)-(\d+)\/(\d+|\*)$/i.exec(header.trim());
  if (!m) return null;
  return { start: Number(m[1]), end: Number(m[2]), total: m[3] === '*' ? null : Number(m[3]) };
}
