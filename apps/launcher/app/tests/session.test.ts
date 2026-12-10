import fs from 'node:fs/promises';
import path from 'node:path';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { ConfigStore, normalizeConfig } from '../src/main/config';
import { HashCache } from '../src/main/hashing';
import { SessionStore } from '../src/main/session';
import { exists, makeTmp } from './helpers/tmp';

let tmp: Awaited<ReturnType<typeof makeTmp>>;
beforeEach(async () => {
  tmp = await makeTmp();
});
afterEach(async () => {
  await tmp.cleanup();
});

const cipher = {
  encrypt: async (s: string) => Buffer.from(`enc:${Buffer.from(s).toString('base64')}`),
  decrypt: async (b: Buffer) => {
    const t = b.toString();
    if (!t.startsWith('enc:')) throw new Error('bad');
    return { plain: Buffer.from(t.slice(4), 'base64').toString() };
  },
};

describe('SessionStore', () => {
  it('persists the token encrypted and reloads it', async () => {
    const file = path.join(tmp.dir, 'session.bin');
    const a = new SessionStore(file, cipher);
    await a.set('secret-token');
    expect((await fs.readFile(file)).toString()).not.toContain('secret-token');
    const b = new SessionStore(file, cipher);
    expect(await b.load()).toBe('secret-token');
    expect(b.get()).toBe('secret-token');
    await b.clear();
    expect(b.get()).toBeNull();
    expect(await exists(file)).toBe(false);
  });

  it('keeps the token in memory only without a cipher', async () => {
    const file = path.join(tmp.dir, 'session.bin');
    const s = new SessionStore(file, null);
    await s.set('t');
    expect(s.get()).toBe('t');
    expect(s.persistent).toBe(false);
    expect(await exists(file)).toBe(false);
    expect(await new SessionStore(file, null).load()).toBeNull();
  });

  it('writes the token again when the OS asks for a re-encrypt (key rotated)', async () => {
    const file = path.join(tmp.dir, 'session.bin');
    await fs.writeFile(file, 'old-key:' + Buffer.from('tok').toString('base64'));
    let encrypted = 0;
    const rotating = {
      encrypt: async (s: string) => {
        encrypted++;
        return cipher.encrypt(s);
      },
      decrypt: async (b: Buffer) => {
        const t = b.toString();
        return t.startsWith('old-key:')
          ? { plain: Buffer.from(t.slice(8), 'base64').toString(), reEncrypt: true }
          : cipher.decrypt(b);
      },
    };
    expect(await new SessionStore(file, rotating).load()).toBe('tok');
    expect(encrypted).toBe(1);
    expect((await fs.readFile(file)).toString()).toBe(`enc:${Buffer.from('tok').toString('base64')}`);
  });

  it('treats an undecryptable file as no session', async () => {
    const file = path.join(tmp.dir, 'session.bin');
    await fs.writeFile(file, 'garbage');
    expect(await new SessionStore(file, cipher).load()).toBeNull();
  });
});

describe('ConfigStore', () => {
  it('round-trips and tolerates a missing or corrupt file', async () => {
    const file = path.join(tmp.dir, 'config.json');
    const c = new ConfigStore(file);
    expect(await c.load()).toEqual({ wowFolder: null, afterLaunch: 'minimize' });
    await c.update({ wowFolder: '/games/wow', afterLaunch: 'stay' });
    expect(await new ConfigStore(file).load()).toEqual({ wowFolder: '/games/wow', afterLaunch: 'stay' });
    await fs.writeFile(file, '{oops');
    expect(await new ConfigStore(file).load()).toEqual({ wowFolder: null, afterLaunch: 'minimize' });
  });
  it('normalizeConfig rejects bad values', () => {
    expect(normalizeConfig({ wowFolder: 5, afterLaunch: 'nope' })).toEqual({
      wowFolder: null,
      afterLaunch: 'minimize',
    });
  });
});

describe('HashCache', () => {
  it('hits only while mtime and size are unchanged, per root', async () => {
    const file = path.join(tmp.dir, 'hc.json');
    const c = new HashCache(file);
    c.set('/r', 'a', 1000.7, 5, 'h1');
    expect(c.get('/r', 'a', 1000.2, 5)).toBe('h1');
    expect(c.get('/r', 'a', 2000, 5)).toBeNull();
    expect(c.get('/r', 'a', 1000, 6)).toBeNull();
    expect(c.get('/other', 'a', 1000, 5)).toBeNull();
    await c.save();
    const d = new HashCache(file);
    await d.load();
    expect(d.get('/r', 'a', 1000, 5)).toBe('h1');
    d.delete('/r', 'a');
    expect(d.get('/r', 'a', 1000, 5)).toBeNull();
  });
  it('survives a corrupt cache file', async () => {
    const file = path.join(tmp.dir, 'hc.json');
    await fs.writeFile(file, 'not json');
    const c = new HashCache(file);
    await c.load();
    expect(c.get('/r', 'a', 1, 1)).toBeNull();
  });
});
