import { randomBytes } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';

const sleep = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));

/** Writes via a temp file in the same folder and renames over the target. */
export async function writeFileAtomic(target: string, data: string | Uint8Array): Promise<void> {
  await fs.mkdir(path.dirname(target), { recursive: true });
  const tmp = `${target}.${randomBytes(4).toString('hex')}.tmp`;
  try {
    await fs.writeFile(tmp, data);
    await renameReplace(tmp, target);
  } catch (e) {
    await fs.rm(tmp, { force: true }).catch(() => undefined);
    throw e;
  }
}

/**
 * fs.rename that retries the transient Windows errors (EPERM/EBUSY/EACCES while an antivirus scanner or the search
 * indexer briefly holds the file). POSIX rename and Node's Windows rename both replace an existing target.
 */
export async function renameReplace(from: string, to: string, attempts = 8): Promise<void> {
  let lastErr: unknown;
  for (let i = 0; i < attempts; i++) {
    try {
      await fs.rename(from, to);
      return;
    } catch (e) {
      lastErr = e;
      const code = (e as NodeJS.ErrnoException).code;
      if (code !== 'EPERM' && code !== 'EBUSY' && code !== 'EACCES') throw e;
      await sleep(100 * (i + 1));
    }
  }
  throw lastErr;
}

export async function removeQuiet(file: string): Promise<void> {
  await fs.rm(file, { force: true }).catch(() => undefined);
}
