import fs from 'node:fs/promises';
import path from 'node:path';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { UserError } from '../src/main/errors';
import { prelaunch } from '../src/main/prelaunch';
import {
  findLocaleDirs,
  stripConfigRealmlist,
  stripRealmlistLines,
  wipeCache,
  writeRealmlists,
} from '../src/main/realmlist';
import { isWowFolder, resolveWowFolder } from '../src/main/wowfolder';
import { exists, makeTmp, write } from './helpers/tmp';

let tmp: Awaited<ReturnType<typeof makeTmp>>;
beforeEach(async () => {
  tmp = await makeTmp();
});
afterEach(async () => {
  await tmp.cleanup();
});

describe('stripRealmlistLines', () => {
  it('removes SET realmlist lines only, keeping EOL style', () => {
    const src = 'SET locale "enUS"\r\nSET realmlist "old.example"\r\nSET gxResolution "1920x1080"\r\n';
    const out = stripRealmlistLines(src);
    expect(out.removed).toBe(1);
    expect(out.text).toBe('SET locale "enUS"\r\nSET gxResolution "1920x1080"\r\n');
  });
  it('is case-insensitive, handles LF and no trailing newline, leaves similar names alone', () => {
    const out = stripRealmlistLines('set REALMLIST x\nSET realmlistbackup "keep"\nSET realmName "keep"');
    expect(out.removed).toBe(1);
    expect(out.text).toBe('SET realmlistbackup "keep"\nSET realmName "keep"');
  });
  it('reports zero when nothing matches', () => {
    expect(stripRealmlistLines('SET a "1"\n')).toEqual({ text: 'SET a "1"\n', removed: 0 });
  });
});

describe('realmlist.wtf', () => {
  it('writes every locale folder and nothing else', async () => {
    await write(tmp.dir, 'Data/enUS/realmlist.wtf', 'set realmlist old\n');
    await write(tmp.dir, 'Data/deDE/x.txt', 'x');
    await write(tmp.dir, 'Data/Interface/y.txt', 'y');
    await write(tmp.dir, 'Data/patch.mpq', 'z');
    expect(await writeRealmlists(tmp.dir, 'play.example.org')).toBe(2);
    expect(await fs.readFile(path.join(tmp.dir, 'Data/enUS/realmlist.wtf'), 'utf8')).toBe(
      'set realmlist play.example.org\r\n',
    );
    expect(await fs.readFile(path.join(tmp.dir, 'Data/deDE/realmlist.wtf'), 'utf8')).toBe(
      'set realmlist play.example.org\r\n',
    );
    expect(await exists(path.join(tmp.dir, 'Data/Interface/realmlist.wtf'))).toBe(false);
    expect((await findLocaleDirs(tmp.dir)).length).toBe(2);
  });
  it('finds a lower-case data folder', async () => {
    await write(tmp.dir, 'data/enGB/a', 'a');
    expect(await writeRealmlists(tmp.dir, 'h')).toBe(1);
  });
});

describe('Config.wtf', () => {
  it('removes the override and leaves the rest', async () => {
    await write(tmp.dir, 'WTF/Config.wtf', 'SET realmlist "old"\nSET locale "enUS"\n');
    expect(await stripConfigRealmlist(tmp.dir)).toBe(true);
    expect(await fs.readFile(path.join(tmp.dir, 'WTF/Config.wtf'), 'utf8')).toBe('SET locale "enUS"\n');
    expect(await stripConfigRealmlist(tmp.dir)).toBe(false);
  });
  it('does nothing without a WTF folder', async () => {
    expect(await stripConfigRealmlist(tmp.dir)).toBe(false);
  });
});

describe('wipeCache', () => {
  it('deletes Cache recursively', async () => {
    await write(tmp.dir, 'Cache/WDB/enUS/itemcache.wdb', 'x');
    expect(await wipeCache(tmp.dir)).toBe('cleared');
    expect(await exists(path.join(tmp.dir, 'Cache'))).toBe(false);
  });
  it('reports absent', async () => {
    expect(await wipeCache(tmp.dir)).toBe('absent');
  });
  it('matches the folder name case-insensitively and leaves siblings', async () => {
    await write(tmp.dir, 'cache/a', 'x');
    await write(tmp.dir, 'Cached/b', 'keep');
    expect(await wipeCache(tmp.dir)).toBe('cleared');
    expect(await exists(path.join(tmp.dir, 'Cached/b'))).toBe(true);
  });
});

describe('prelaunch', () => {
  async function fakeInstall() {
    await write(tmp.dir, 'Wow.exe', 'MZ');
    await write(tmp.dir, 'Data/enUS/a', 'a');
    await write(tmp.dir, 'WTF/Config.wtf', 'SET realmlist "old"\nSET x "1"\n');
    await write(tmp.dir, 'Cache/WDB/x', 'x');
  }

  it('does all three steps, wiping the Cache on every call', async () => {
    await fakeInstall();
    const r = await prelaunch({ root: tmp.dir, realmlistHost: 'h.example', wowRunning: false });
    expect(r).toEqual({ locales: 1, configChanged: true, cache: 'cleared' });
    // Second launch with a new Cache folder: wiped again even though nothing was patched.
    await write(tmp.dir, 'Cache/WDB/y', 'y');
    const r2 = await prelaunch({ root: tmp.dir, realmlistHost: 'h.example', wowRunning: false });
    expect(r2.cache).toBe('cleared');
    expect(await exists(path.join(tmp.dir, 'Cache'))).toBe(false);
  });

  it('skips the wipe (and says so) when WoW is running', async () => {
    await fakeInstall();
    const r = await prelaunch({ root: tmp.dir, realmlistHost: 'h', wowRunning: true });
    expect(r.cache).toBe('skipped');
    expect(await exists(path.join(tmp.dir, 'Cache/WDB/x'))).toBe(true);
  });

  it('aborts with a clear error when no locale folder exists', async () => {
    await write(tmp.dir, 'Wow.exe', 'MZ');
    await expect(prelaunch({ root: tmp.dir, realmlistHost: 'h', wowRunning: false })).rejects.toBeInstanceOf(UserError);
  });
});

describe('wow folder resolution', () => {
  it('isWowFolder is case-insensitive about Wow.exe', async () => {
    await write(tmp.dir, 'WOW.EXE', 'MZ');
    expect(await isWowFolder(tmp.dir)).toBe(true);
    expect(await isWowFolder(path.join(tmp.dir, 'nope'))).toBe(false);
  });

  it('prefers a valid saved folder, then the exe folder, then nothing', async () => {
    const other = await makeTmp();
    try {
      await write(tmp.dir, 'Wow.exe', 'MZ');
      await write(other.dir, 'Wow.exe', 'MZ');
      expect(await resolveWowFolder(other.dir, tmp.dir)).toEqual({ folder: other.dir, source: 'config', valid: true });
      expect(await resolveWowFolder(null, tmp.dir)).toEqual({ folder: tmp.dir, source: 'portable', valid: true });
      expect(await resolveWowFolder('/nonexistent/x', tmp.dir)).toEqual({
        folder: tmp.dir,
        source: 'portable',
        valid: true,
      });
      expect(await resolveWowFolder(null, null)).toEqual({ folder: null, source: 'none', valid: false });
      const empty = await makeTmp();
      try {
        expect(await resolveWowFolder(null, empty.dir)).toEqual({ folder: null, source: 'none', valid: false });
        expect(await resolveWowFolder('/gone', empty.dir)).toEqual({ folder: '/gone', source: 'config', valid: false });
      } finally {
        await empty.cleanup();
      }
    } finally {
      await other.cleanup();
    }
  });
});
