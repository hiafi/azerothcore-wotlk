import { execFile, spawn } from 'node:child_process';
import path from 'node:path';
import { UserError } from './errors';
import { findEntry } from './wowfolder';

/** True when `tasklist /fo csv /nh` output lists Wow.exe (the CSV's first column is the quoted image name). */
export function parseTasklist(stdout: string): boolean {
  return stdout.split(/\r?\n/).some((line) => /^"wow\.exe"/i.test(line.trim()));
}

function run(cmd: string, args: string[]): Promise<{ code: number; stdout: string }> {
  return new Promise((resolve) => {
    execFile(cmd, args, { windowsHide: true, timeout: 10000 }, (err, stdout) => {
      const code = err
        ? typeof (err as { code?: unknown }).code === 'number'
          ? (err as { code: number }).code
          : 1
        : 0;
      resolve({ code, stdout: String(stdout ?? '') });
    });
  });
}

type Runner = (cmd: string, args: string[]) => Promise<{ code: number; stdout: string }>;

/**
 * Fails closed: if the process list cannot be read (tasklist missing, blocked by policy, timed out) this throws instead
 * of claiming WoW is not running, because patching a running client fails halfway on its locked files.
 */
export async function isWowRunning(
  platform: NodeJS.Platform = process.platform,
  runner: Runner = run,
): Promise<boolean> {
  if (platform === 'win32') {
    const r = await runner('tasklist', ['/fi', 'imagename eq Wow.exe', '/fo', 'csv', '/nh']);
    if (r.code !== 0) {
      throw new UserError('Could not check whether WoW is running. Close the game if it is open, then try again.');
    }
    return parseTasklist(r.stdout);
  }
  // Dev boxes: a wine-run client shows up as a process named Wow.exe. pgrep exits 1 for "no match"; anything else
  // (not installed, bad option) is a failed check.
  const r = await runner('pgrep', ['-ix', 'wow.exe']);
  if (r.code === 0) return true;
  if (r.code === 1) return false;
  throw new UserError('Could not check whether WoW is running. Close the game if it is open, then try again.');
}

/** Starts Wow.exe from the game folder, detached, resolving once the process has actually spawned. */
export async function launchWow(root: string, opts: { wrapper?: string } = {}): Promise<void> {
  const exe = await findEntry(root, 'Wow.exe');
  if (!exe) throw new UserError('Wow.exe was not found in the game folder.');
  const [cmd, args] = opts.wrapper ? [opts.wrapper, [exe]] : [path.join(root, exe), []];
  await new Promise<void>((resolve, reject) => {
    const child = spawn(cmd, args, { cwd: root, detached: true, stdio: 'ignore', windowsHide: false });
    child.once('error', (e) => reject(new UserError(`Could not start WoW: ${(e as Error).message}`)));
    child.once('spawn', () => {
      child.unref();
      resolve();
    });
  });
}
