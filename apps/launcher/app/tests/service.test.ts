import fs from 'node:fs/promises';
import path from 'node:path';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import type { ApiClient } from '../src/main/api';
import { ConfigStore } from '../src/main/config';
import { HttpError, SessionExpiredError, UserError } from '../src/main/errors';
import { HashCache } from '../src/main/hashing';
import { LauncherService } from '../src/main/service';
import { SessionStore } from '../src/main/session';
import type { AfterLaunch, PatchProgress } from '../src/shared/types';
import type { FakeServer } from './helpers/fakeServer';
import { startFakeServer } from './helpers/fakeServer';
import { exists, makeTmp, write } from './helpers/tmp';

let tmp: Awaited<ReturnType<typeof makeTmp>>;
let server: FakeServer | null = null;
beforeEach(async () => {
  tmp = await makeTmp();
});
afterEach(async () => {
  await server?.close();
  server = null;
  await tmp.cleanup();
});

const ACCOUNT = { username: 'TESTER', joindate: null, last_login: null };

function fakeApi(over: Partial<Record<keyof ApiClient, unknown>> = {}): ApiClient {
  return {
    login: vi.fn(async () => ({ token: 'tok', account: ACCOUNT })),
    register: vi.fn(async () => ({ token: 'tok', account: ACCOUNT })),
    logout: vi.fn(async () => undefined),
    me: vi.fn(async () => ACCOUNT),
    changePassword: vi.fn(async () => undefined),
    status: vi.fn(async () => ({ authserverUp: true, realms: [], online: 0, news: [], updatedAt: null })),
    ...over,
  } as unknown as ApiClient;
}

async function build(
  opts: {
    api?: ApiClient;
    wowDir?: string | null;
    wowRunning?: () => boolean;
    files?: Map<string, Buffer>;
    token?: string;
    portableDir?: string | null;
  } = {},
) {
  const gameDir = path.join(tmp.dir, 'game');
  await fs.mkdir(gameDir, { recursive: true });
  const data = path.join(tmp.dir, 'ud');
  await fs.mkdir(data, { recursive: true });
  server = await startFakeServer({ files: opts.files ?? new Map(), token: opts.token ?? 'tok' });
  const session = new SessionStore(path.join(data, 's.bin'), null);
  await session.set('tok');
  const config = new ConfigStore(path.join(data, 'config.json'));
  await config.load();
  if (opts.wowDir !== null) await config.update({ wowFolder: opts.wowDir ?? gameDir });
  const events: PatchProgress[] = [];
  const launched: string[] = [];
  const after: AfterLaunch[] = [];
  const order: string[] = [];
  const svc = new LauncherService({
    server: server.url,
    realmlistHost: 'play.example.org',
    api: opts.api ?? fakeApi(),
    session,
    config,
    cache: new HashCache(null),
    portableDir: opts.portableDir ?? null,
    isWowRunning: async () => opts.wowRunning?.() ?? false,
    launchWow: async (root) => {
      order.push('launch');
      launched.push(root);
    },
    pickFolder: async () => null,
    onProgress: (p) => events.push(p),
    onLaunched: (a) => after.push(a),
    patcherTuning: { backoffMs: () => 1, progressIntervalMs: 0 },
  });
  return { svc, gameDir, session, config, events, launched, after, order };
}

async function fakeInstall(dir: string) {
  await write(dir, 'Wow.exe', 'MZ');
  await write(dir, 'Data/enUS/x', 'x');
  await write(dir, 'Cache/WDB/stale', 'stale');
}

describe('auth', () => {
  it('login stores the session and reports the account', async () => {
    const { svc, session } = await build();
    await session.clear();
    const s = await svc.login('tester', 'pw1234');
    expect(s).toMatchObject({ loggedIn: true, account: { username: 'TESTER' } });
    expect(session.get()).toBe('tok');
  });

  it('login validates input before calling the API', async () => {
    const api = fakeApi();
    const { svc } = await build({ api });
    await expect(svc.login('', 'x')).rejects.toBeInstanceOf(UserError);
    await expect(svc.login('a', '')).rejects.toBeInstanceOf(UserError);
    expect(api.login).not.toHaveBeenCalled();
  });

  it('register validates, then passes the invite code through', async () => {
    const api = fakeApi();
    const { svc } = await build({ api });
    await expect(svc.register('CODE', 'x', 'pw1234')).rejects.toBeInstanceOf(UserError);
    await svc.register(' CODE ', 'Newbie', 'pw1234', ' a@b.co ');
    expect(api.register).toHaveBeenCalledWith('CODE', 'Newbie', 'pw1234', 'a@b.co');
  });

  it('restores a stored session once, via /api/me', async () => {
    const api = fakeApi();
    const { svc } = await build({ api });
    const s = await svc.getAuthState();
    expect(s.loggedIn).toBe(true);
    await svc.getAuthState();
    expect(api.me).toHaveBeenCalledTimes(1);
  });

  it('an expired stored session lands on login with a notice (shown once)', async () => {
    const api = fakeApi({
      me: vi.fn(async () => {
        throw new HttpError(401, 'Not logged in', 'unauthorized');
      }),
    });
    const { svc, session } = await build({ api });
    const s = await svc.getAuthState();
    expect(s.loggedIn).toBe(false);
    expect(s.notice).toMatch(/expired/);
    expect(session.get()).toBeNull();
    expect((await svc.getAuthState()).notice).toBeNull();
  });

  it('a banned account is signed out with the reason', async () => {
    const api = fakeApi({ me: vi.fn(async () => ({ ...ACCOUNT, banned: { reason: 'cheating', unbanDate: null } })) });
    const { svc } = await build({ api });
    const s = await svc.getAuthState();
    expect(s.loggedIn).toBe(false);
    expect(s.notice).toMatch(/banned: cheating/);
  });

  it('an unreachable server keeps the token but shows login with a hint', async () => {
    const api = fakeApi({
      me: vi.fn(async () => {
        throw Object.assign(new TypeError('fetch failed'), { cause: { code: 'ECONNREFUSED' } });
      }),
    });
    const { svc, session } = await build({ api });
    const s = await svc.getAuthState();
    expect(s.loggedIn).toBe(false);
    expect(s.notice).toMatch(/Could not reach/);
    expect(session.get()).toBe('tok');
  });

  it('logout revokes server-side and clears locally, even if the request fails', async () => {
    const api = fakeApi({
      logout: vi.fn(async () => {
        throw new Error('down');
      }),
    });
    const { svc, session } = await build({ api });
    await svc.getAuthState();
    const s = await svc.logout();
    expect(s.loggedIn).toBe(false);
    expect(session.get()).toBeNull();
  });

  it('change password: a wrong current password does not log the player out', async () => {
    const api = fakeApi({
      changePassword: vi.fn(async () => {
        throw new HttpError(403, 'Current password is incorrect', 'wrong_password');
      }),
    });
    const { svc, session } = await build({ api });
    await expect(svc.changePassword('old', 'newpass1')).rejects.toMatchObject({ code: 'wrong_password' });
    expect(session.get()).toBe('tok');
  });

  it('change password: a 401 expires the session', async () => {
    const api = fakeApi({
      changePassword: vi.fn(async () => {
        throw new HttpError(401, 'Not logged in', 'unauthorized');
      }),
    });
    const { svc, session } = await build({ api });
    await expect(svc.changePassword('old', 'newpass1')).rejects.toBeInstanceOf(SessionExpiredError);
    expect(session.get()).toBeNull();
  });
});

describe('settings and WoW folder', () => {
  it('defaults to the folder holding the portable exe when it has Wow.exe', async () => {
    const exeDir = path.join(tmp.dir, 'exedir');
    await write(exeDir, 'Wow.exe', 'MZ');
    const { svc } = await build({ wowDir: null, portableDir: exeDir });
    expect(await svc.getSettings()).toMatchObject({
      wowFolder: exeDir,
      wowFolderValid: true,
      wowFolderSource: 'portable',
    });
  });

  it('asks (no folder) when the exe folder has no Wow.exe', async () => {
    const exeDir = path.join(tmp.dir, 'exedir');
    await fs.mkdir(exeDir, { recursive: true });
    const { svc } = await build({ wowDir: null, portableDir: exeDir });
    expect(await svc.getSettings()).toMatchObject({ wowFolder: null, wowFolderValid: false, wowFolderSource: 'none' });
  });
});

describe('runPatch', () => {
  const files = () =>
    new Map<string, Buffer>([
      ['Data/patch-Z.mpq', Buffer.from('mpq-bytes'.repeat(1000))],
      ['Interface/AddOns/Foo/Foo.toc', Buffer.from('## Title: Foo')],
    ]);

  it('check: reports pending files and changes nothing on disk', async () => {
    const { svc, gameDir } = await build({ files: files() });
    await fakeInstall(gameDir);
    const s = await svc.runPatch('check');
    expect(s.pendingFiles).toBe(2);
    expect(s.pendingBytes).toBeGreaterThan(0);
    expect(await exists(path.join(gameDir, 'Data/patch-Z.mpq'))).toBe(false);
    expect(await exists(path.join(gameDir, 'Cache/WDB/stale'))).toBe(true);
  });

  it('check is allowed while WoW runs; update is not', async () => {
    const { svc, gameDir } = await build({ files: files(), wowRunning: () => true });
    await fakeInstall(gameDir);
    await expect(svc.runPatch('check')).resolves.toBeTruthy();
    await expect(svc.runPatch('update')).rejects.toThrow(/WoW is running/);
    await expect(svc.runPatch('play')).rejects.toThrow(/WoW is running/);
    expect(await exists(path.join(gameDir, 'Cache/WDB/stale'))).toBe(true);
  });

  it('update: downloads the whole manifest, addons included, and does not launch', async () => {
    const { svc, gameDir, launched } = await build({ files: files() });
    await fakeInstall(gameDir);
    const s = await svc.runPatch('update');
    expect(s).toMatchObject({ updated: 2, failed: 0, launched: false });
    expect(await exists(path.join(gameDir, 'Interface/AddOns/Foo/Foo.toc'))).toBe(true);
    expect(launched).toEqual([]);
    expect(await exists(path.join(gameDir, 'Cache/WDB/stale'))).toBe(true); // wiped at launch, not on update
  });

  it('play: patches, writes realmlist, wipes Cache, launches, then applies after-launch', async () => {
    const { svc, gameDir, launched, after, config } = await build({ files: files() });
    await fakeInstall(gameDir);
    await write(gameDir, 'WTF/Config.wtf', 'SET realmlist "old"\nSET x "1"\n');
    await config.update({ afterLaunch: 'close' });
    const s = await svc.runPatch('play');
    expect(s).toMatchObject({ launched: true, cache: 'cleared', failed: 0 });
    expect(await fs.readFile(path.join(gameDir, 'Data/enUS/realmlist.wtf'), 'utf8')).toBe(
      'set realmlist play.example.org\r\n',
    );
    expect(await fs.readFile(path.join(gameDir, 'WTF/Config.wtf'), 'utf8')).toBe('SET x "1"\n');
    expect(await exists(path.join(gameDir, 'Cache'))).toBe(false);
    expect(launched).toEqual([gameDir]);
    expect(after).toEqual(['close']);
  });

  it('play twice: the Cache folder is wiped again on every launch, even with nothing to patch', async () => {
    const { svc, gameDir, launched } = await build({ files: files() });
    await fakeInstall(gameDir);
    await svc.runPatch('play');
    await write(gameDir, 'Cache/WDB/again', 'x');
    const s = await svc.runPatch('play');
    expect(s.updated).toBe(0);
    expect(s.cache).toBe('cleared');
    expect(await exists(path.join(gameDir, 'Cache'))).toBe(false);
    expect(launched).toHaveLength(2);
  });

  it('play: WoW starting after the update check refuses before prelaunch touches realmlist.wtf or Config.wtf', async () => {
    let calls = 0;
    const { svc, gameDir, launched } = await build({ files: files(), wowRunning: () => ++calls > 1 });
    await fakeInstall(gameDir);
    await write(gameDir, 'WTF/Config.wtf', 'SET realmlist "old"\nSET x "1"\n');
    await expect(svc.runPatch('play')).rejects.toThrow(/already running/);
    expect(launched).toEqual([]);
    expect(await fs.readFile(path.join(gameDir, 'WTF/Config.wtf'), 'utf8')).toBe('SET realmlist "old"\nSET x "1"\n');
    expect(await exists(path.join(gameDir, 'Data/enUS/realmlist.wtf'))).toBe(false);
    expect(await exists(path.join(gameDir, 'Cache/WDB/stale'))).toBe(true);
  });

  it('play: a failed download blocks the launch and the Cache wipe', async () => {
    const f = files();
    const { svc, gameDir, launched } = await build({ files: f });
    await fakeInstall(gameDir);
    server!.opts.extra = (req, res) => (req.url === '/Data/patch-Z.mpq' ? (res.writeHead(404).end(), true) : false);
    const s = await svc.runPatch('play');
    expect(s.failed).toBe(1);
    expect(s.launched).toBe(false);
    expect(launched).toEqual([]);
    expect(await exists(path.join(gameDir, 'Cache/WDB/stale'))).toBe(true);
  });

  it('play: no realmlist.wtf written (no locale folder) aborts before launching', async () => {
    const { svc, gameDir, launched } = await build({ files: new Map() });
    await write(gameDir, 'Wow.exe', 'MZ');
    await expect(svc.runPatch('play')).rejects.toBeInstanceOf(UserError);
    expect(launched).toEqual([]);
  });

  it('needs a valid WoW folder', async () => {
    const { svc } = await build({ wowDir: null });
    await expect(svc.runPatch('check')).rejects.toThrow(/WoW folder/);
  });

  it('a 401 from the patch server expires the session and surfaces session_expired', async () => {
    const { svc, gameDir, session } = await build({ files: files(), token: 'different' });
    await fakeInstall(gameDir);
    await expect(svc.runPatch('check')).rejects.toBeInstanceOf(SessionExpiredError);
    expect(session.get()).toBeNull();
    const a = await svc.getAuthState();
    expect(a.loggedIn).toBe(false);
    expect(a.notice).toMatch(/expired/);
  });

  it('only one run at a time; cancel ends it cleanly', async () => {
    const big = Buffer.alloc(3_000_000, 7);
    const { svc, gameDir } = await build({ files: new Map([['Data/big.mpq', big]]) });
    await fakeInstall(gameDir);
    server!.opts.extra = async (req, res) => {
      if (req.url !== '/Data/big.mpq') return false;
      res.writeHead(200, { 'Content-Length': big.length });
      res.write(big.subarray(0, 100_000));
      await new Promise((r) => setTimeout(r, 1500));
      res.destroy();
      return true;
    };
    const run = svc.runPatch('update');
    await new Promise((r) => setTimeout(r, 150));
    await expect(svc.runPatch('check')).rejects.toThrow(/already in progress/);
    svc.cancel();
    const s = await run;
    expect(s.cancelled).toBe(true);
    expect(svc.busy).toBe(false);
  });
});
