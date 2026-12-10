import fs from 'node:fs/promises';
import path from 'node:path';
import type { Settings } from '../shared/types';

/** Finds `name` in `dir`, ignoring case (Wow.exe, WOW.EXE, ...). Returns the real entry name or null. */
export async function findEntry(dir: string, name: string): Promise<string | null> {
  try {
    const entries = await fs.readdir(dir);
    const lower = name.toLowerCase();
    return entries.find((e) => e.toLowerCase() === lower) ?? null;
  } catch {
    return null;
  }
}

/** A folder is a WoW folder when it contains Wow.exe. */
export async function isWowFolder(dir: string): Promise<boolean> {
  const exe = await findEntry(dir, 'Wow.exe');
  if (!exe) return false;
  try {
    return (await fs.stat(path.join(dir, exe))).isFile();
  } catch {
    return false;
  }
}

export interface ResolvedWowFolder {
  folder: string | null;
  source: Settings['wowFolderSource'];
  valid: boolean;
}

/**
 * Which folder to use: the one the player saved (while it still has Wow.exe), else the folder holding the portable
 * exe if that has Wow.exe, else none (the player picks one).
 */
export async function resolveWowFolder(
  configured: string | null,
  portableDir: string | null,
): Promise<ResolvedWowFolder> {
  if (configured && (await isWowFolder(configured))) return { folder: configured, source: 'config', valid: true };
  if (portableDir && (await isWowFolder(portableDir))) return { folder: portableDir, source: 'portable', valid: true };
  // A saved folder that lost its Wow.exe is still shown, flagged invalid, so the player sees what is wrong.
  if (configured) return { folder: configured, source: 'config', valid: false };
  return { folder: null, source: 'none', valid: false };
}
