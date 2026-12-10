import fs from 'node:fs/promises';
import path from 'node:path';
import { randomBytes } from 'node:crypto';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { SelfUpdater, probeWritable } from '../src/main/selfupdate';
import type { UpdaterState } from '../src/shared/types';
import type { FakeServer } from './helpers/fakeServer';
import { sha256, startFakeServer } from './helpers/fakeServer';
import { exists, makeTmp, write } from './helpers/tmp';

let tmp: Awaited<ReturnType<typeof makeTmp>>;
let server: FakeServer | null = null;
beforeEach(async () => {
  tmp = await makeTmp();
});
afterEach(async () => {
  await server?.close();
  server = null;
  await fs.chmod(tmp.dir, 0o755).catch(() => undefined);
  await tmp.cleanup();
});

const OLD_EXE = Buffer.from('OLD-LAUNCHER-BINARY');
const NEW_EXE = randomBytes(50_000);

async function feed(opts: { version?: string; exe?: Buffer; declared?: Buffer; token?: boolean } = {}) {
  const exe = opts.exe ?? NEW_EXE;
  const declared = opts.declared ?? exe;
  const files = new Map<string, Buffer>([
    ['launcher/Launcher.exe', exe],
    [
      'launcher/version.json',
      Buffer.from(
        JSON.stringify({ version: opts.version ?? '2.0.0', sha256: sha256(declared), size: declared.length }),
      ),
    ],
  ]);
  server = await startFakeServer({ files });
  return server;
}

async function setup(
  over: { exePath?: string | null; justUpdated?: boolean; relaunch?: (p: string) => Promise<void> } = {},
) {
  const exePath = path.join(tmp.dir, 'Launcher.exe');
  await write(tmp.dir, 'Launcher.exe', OLD_EXE);
  const states: UpdaterState[] = [];
  const relaunched: string[] = [];
  const u = new SelfUpdater({
    currentVersion: '1.0.0',
    server: server!.url,
    exePath: over.exePath === undefined ? exePath : over.exePath,
    onState: (s) => states.push(s),
    relaunch: over.relaunch ?? (async (p) => void relaunched.push(p)),
    ...(over.justUpdated ? { justUpdated: true } : {}),
    stallTimeoutMs: 500,
  });
  return { u, exePath, states, relaunched };
}

describe('SelfUpdater.check progress', () => {
  it('does not push a state per chunk (throttled), but the final state carries progress 1', async () => {
    const big = Buffer.alloc(2 * 1024 * 1024, 7);
    await feed({ exe: big });
    const { u, states } = await setup();
    const s = await u.check();
    expect(s.phase).toBe('ready');
    const downloading = states.filter((x) => x.phase === 'downloading' && (x.progress ?? 0) > 0);
    expect(downloading.length).toBeLessThan(20);
    expect(states[states.length - 1]).toMatchObject({ phase: 'ready', progress: 1 });
  });
});

describe('SelfUpdater.check', () => {
  it('downloads a newer exe to <exe>.new beside the real exe and reaches "ready"', async () => {
    await feed();
    const { u, exePath, states } = await setup();
    const s = await u.check();
    expect(s.phase).toBe('ready');
    expect(s.newVersion).toBe('2.0.0');
    expect(await fs.readFile(`${exePath}.new`)).toEqual(NEW_EXE);
    expect(await fs.readFile(exePath)).toEqual(OLD_EXE); // the running exe is untouched until install
    expect(states.map((x) => x.phase)).toContain('downloading');
    expect(server!.requests.map((r) => r.path)).toEqual(['launcher/version.json', 'launcher/Launcher.exe']);
  });

  it('does not touch the network when unpackaged (no portable exe path)', async () => {
    await feed();
    const { u } = await setup({ exePath: null });
    expect((await u.check()).phase).toBe('idle');
    expect(server!.requests).toHaveLength(0);
  });

  it('does not check right after an update', async () => {
    await feed();
    const { u } = await setup({ justUpdated: true });
    expect((await u.check()).phase).toBe('idle');
    expect(server!.requests).toHaveLength(0);
  });

  it('does nothing when the version is equal or older', async () => {
    await feed({ version: '1.0.0' });
    const { u, exePath } = await setup();
    expect((await u.check()).phase).toBe('uptodate');
    expect(await exists(`${exePath}.new`)).toBe(false);
    expect(server!.requests.map((r) => r.path)).toEqual(['launcher/version.json']);
    await server!.close();
    await feed({ version: '0.9.0' });
    const second = await setup();
    expect((await second.u.check()).phase).toBe('uptodate');
  });

  it('rejects an exe whose hash does not match version.json, and deletes it', async () => {
    await feed({ exe: NEW_EXE, declared: randomBytes(NEW_EXE.length) });
    const { u, exePath } = await setup();
    const s = await u.check();
    expect(s.phase).toBe('error');
    expect(await exists(`${exePath}.new`)).toBe(false);
    expect(await fs.readFile(exePath)).toEqual(OLD_EXE);
    await expect(u.install()).rejects.toThrow();
  });

  it('rejects an exe whose size does not match', async () => {
    await feed({ exe: NEW_EXE, declared: NEW_EXE.subarray(0, 100) });
    const { u, exePath } = await setup();
    expect((await u.check()).phase).toBe('error');
    expect(await exists(`${exePath}.new`)).toBe(false);
  });

  it('a missing feed is silent (idle), not an error banner', async () => {
    server = await startFakeServer({ files: new Map() });
    const { u } = await setup();
    expect((await u.check()).phase).toBe('idle');
  });

  it('garbage in version.json is ignored', async () => {
    server = await startFakeServer({ files: new Map([['launcher/version.json', Buffer.from('<html>')]]) });
    const { u } = await setup();
    expect((await u.check()).phase).toBe('idle');
  });

  it('reuses a complete verified .new, discards a corrupt one', async () => {
    await feed();
    const { u, exePath } = await setup();
    await fs.writeFile(`${exePath}.new`, NEW_EXE);
    await u.check();
    expect(server!.requests.map((r) => r.path)).toEqual(['launcher/version.json']);

    await server!.close();
    await feed();
    const second = await setup();
    await fs.writeFile(`${exePath}.new`, Buffer.from('half a file'));
    expect((await second.u.check()).phase).toBe('ready');
    expect(await fs.readFile(`${exePath}.new`)).toEqual(NEW_EXE);
  });

  it.skipIf(process.getuid?.() === 0)('tells the player when the folder is not writable', async () => {
    await feed();
    const { u, exePath } = await setup();
    await fs.chmod(tmp.dir, 0o555);
    const s = await u.check();
    expect(s.phase).toBe('unavailable');
    expect(s.message).toMatch(/cannot replace itself/);
    expect(s.newVersion).toBe('2.0.0');
    expect(server!.requests.map((r) => r.path)).toEqual(['launcher/version.json']);
    await fs.chmod(tmp.dir, 0o755);
    expect(await exists(`${exePath}.new`)).toBe(false);
  });

  it.skipIf(process.getuid?.() === 0)('probeWritable reflects folder permissions', async () => {
    expect(await probeWritable(tmp.dir)).toBe(true);
    await fs.chmod(tmp.dir, 0o555);
    expect(await probeWritable(tmp.dir)).toBe(false);
    expect(await probeWritable(path.join(tmp.dir, 'does-not-exist'))).toBe(false);
  });
});

describe('SelfUpdater.install', () => {
  it('swaps: running exe -> .old, .new -> exe, relaunches the new one', async () => {
    await feed();
    const { u, exePath, relaunched } = await setup();
    await u.check();
    await u.install();
    expect(await fs.readFile(exePath)).toEqual(NEW_EXE);
    expect(await fs.readFile(`${exePath}.old`)).toEqual(OLD_EXE);
    expect(await exists(`${exePath}.new`)).toBe(false);
    expect(relaunched).toEqual([exePath]);
  });

  it.skipIf(process.platform === 'win32')('the new file keeps the replaced exe permissions', async () => {
    await feed();
    const { u, exePath } = await setup();
    await fs.chmod(exePath, 0o755);
    await u.check();
    await u.install();
    expect((await fs.stat(exePath)).mode & 0o777).toBe(0o755);
  });

  it('the next start deletes .old', async () => {
    await feed();
    const { u, exePath } = await setup();
    await u.check();
    await u.install();
    await u.cleanupOld();
    expect(await exists(`${exePath}.old`)).toBe(false);
    expect(await fs.readFile(exePath)).toEqual(NEW_EXE);
  });

  it('rolls back when the new exe cannot be started', async () => {
    await feed();
    const { u, exePath } = await setup({
      relaunch: async () => {
        throw new Error('spawn failed');
      },
    });
    await u.check();
    await expect(u.install()).rejects.toThrow('spawn failed');
    expect(await fs.readFile(exePath)).toEqual(OLD_EXE);
    expect(await exists(`${exePath}.old`)).toBe(false);
  });

  it('refuses when .new was tampered with after the download', async () => {
    await feed();
    const { u, exePath, relaunched } = await setup();
    await u.check();
    await fs.writeFile(`${exePath}.new`, randomBytes(NEW_EXE.length));
    await expect(u.install()).rejects.toThrow(/verification/);
    expect(await fs.readFile(exePath)).toEqual(OLD_EXE);
    expect(await exists(`${exePath}.new`)).toBe(false);
    expect(relaunched).toEqual([]);
  });

  it('refuses when nothing is ready', async () => {
    await feed({ version: '1.0.0' });
    const { u } = await setup();
    await u.check();
    await expect(u.install()).rejects.toThrow(/No update/);
  });

  it('replaces a stale .old from an earlier update', async () => {
    await feed();
    const { u, exePath } = await setup();
    await write(tmp.dir, 'Launcher.exe.old', 'ancient');
    await u.check();
    await u.install();
    expect(await fs.readFile(`${exePath}.old`)).toEqual(OLD_EXE);
  });
});
