import fs from 'node:fs/promises';
import path from 'node:path';
import { writeFileAtomic } from './atomicfile';
import { findEntry } from './wowfolder';

const LOCALE_RE = /^[a-z]{2}[A-Z]{2}$/;

/** Locale folders under Data/ (enUS, deDE, ...). */
export async function findLocaleDirs(root: string): Promise<string[]> {
  const data = await findEntry(root, 'Data');
  if (!data) return [];
  const dataDir = path.join(root, data);
  const out: string[] = [];
  for (const entry of await fs.readdir(dataDir, { withFileTypes: true })) {
    if (entry.isDirectory() && LOCALE_RE.test(entry.name)) out.push(path.join(dataDir, entry.name));
  }
  return out;
}

/** Writes `set realmlist <host>` to Data/<locale>/realmlist.wtf for every locale folder; returns how many. */
export async function writeRealmlists(root: string, host: string): Promise<number> {
  const dirs = await findLocaleDirs(root);
  for (const dir of dirs) {
    const existing = await findEntry(dir, 'realmlist.wtf');
    await writeFileAtomic(path.join(dir, existing ?? 'realmlist.wtf'), `set realmlist ${host}\r\n`);
  }
  return dirs.length;
}

/** Removes every `SET realmlist ...` line from a Config.wtf text, leaving other lines and the EOL style intact. */
export function stripRealmlistLines(text: string): { text: string; removed: number } {
  const parts = text.split(/(\r\n|\n)/); // keeps the separators at the odd indexes
  const kept: string[] = [];
  let removed = 0;
  for (let i = 0; i < parts.length; i += 2) {
    const line = parts[i] ?? '';
    const eol = parts[i + 1] ?? '';
    if (/^\s*SET\s+realmlist\b/i.test(line)) {
      removed++;
      continue;
    }
    kept.push(line + eol);
  }
  return { text: kept.join(''), removed };
}

/** Removes a `SET realmlist` override from WTF/Config.wtf if present. Returns true when the file was changed. */
export async function stripConfigRealmlist(root: string): Promise<boolean> {
  const wtf = await findEntry(root, 'WTF');
  if (!wtf) return false;
  const cfgName = await findEntry(path.join(root, wtf), 'Config.wtf');
  if (!cfgName) return false;
  const file = path.join(root, wtf, cfgName);
  const original = await fs.readFile(file, 'utf8');
  const { text, removed } = stripRealmlistLines(original);
  if (removed === 0) return false;
  await writeFileAtomic(file, text);
  return true;
}

export type CacheWipeResult = 'cleared' | 'absent' | 'failed';

/** Deletes the client's Cache/ folder (WDB item/creature/quest caches). */
export async function wipeCache(root: string): Promise<CacheWipeResult> {
  const name = await findEntry(root, 'Cache');
  if (!name) return 'absent';
  const dir = path.join(root, name);
  try {
    await fs.rm(dir, { recursive: true, force: true, maxRetries: 3, retryDelay: 150 });
  } catch {
    return 'failed';
  }
  return (await findEntry(root, 'Cache')) ? 'failed' : 'cleared';
}
