import fs from 'node:fs/promises';
import path from 'node:path';
import { randomBytes } from 'node:crypto';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { SessionExpiredError } from '../src/main/errors';
import { AbortedError, HashCache } from '../src/main/hashing';
import { ManifestError } from '../src/main/manifest';
import { Patcher } from '../src/main/patcher';
import type { PatchProgress } from '../src/shared/types';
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
  await tmp.cleanup();
});

const TOKEN = 'tok123';

function mkPatcher(over: Partial<ConstructorParameters<typeof Patcher>[0]> = {}) {
  const events: PatchProgress[] = [];
  const ctrl = new AbortController();
  const cache = new HashCache(null);
  const p = new Patcher({
    server: server!.url,
    getToken: () => TOKEN,
    root: tmp.dir,
    cache,
    onProgress: (e) => events.push(e),
    signal: ctrl.signal,
    backoffMs: () => 5,
    progressIntervalMs: 0,
    ...over,
  });
  return { p, events, ctrl, cache };
}

const files = () =>
  new Map<string, Buffer>([
    ['Data/patch-Z.mpq', randomBytes(300_000)],
    ['dbc/Spell.dbc', Buffer.from('spell data')],
    ['Interface/AddOns/My Addon/My Addon.toc', Buffer.from('## Title: x')],
  ]);

describe('Patcher: manifest and scan', () => {
  it('fetches the manifest with the Bearer token and plain encoding', async () => {
    server = await startFakeServer({ files: files(), token: TOKEN });
    const { p } = mkPatcher();
    const entries = await p.fetchManifest();
    expect(entries).toHaveLength(3);
    expect(server.requests[0]).toMatchObject({ path: 'manifest.txt', auth: `Bearer ${TOKEN}` });
  });

  it('turns 401 into SessionExpiredError', async () => {
    server = await startFakeServer({ files: files(), token: 'other' });
    await expect(mkPatcher().p.fetchManifest()).rejects.toBeInstanceOf(SessionExpiredError);
  });

  it('rejects a hostile manifest before touching disk', async () => {
    server = await startFakeServer({
      files: new Map(),
      extra: (req, res) => {
        if (req.url === '/manifest.txt') {
          res.end(`../../evil|${'a'.repeat(64)}|1\n`);
          return true;
        }
        return false;
      },
    });
    await expect(mkPatcher().p.fetchManifest()).rejects.toBeInstanceOf(ManifestError);
    expect(await fs.readdir(tmp.dir)).toEqual([]);
  });

  it('scan: missing and different files are pending, matching ones are not', async () => {
    const f = files();
    server = await startFakeServer({ files: f });
    await write(tmp.dir, 'Data/patch-Z.mpq', f.get('Data/patch-Z.mpq')!); // good
    await write(tmp.dir, 'dbc/Spell.dbc', Buffer.from('spell DATA')); // same size (10), wrong content
    const { p } = mkPatcher();
    const entries = await p.fetchManifest();
    const scan = await p.scan(entries, { verify: false });
    expect(scan.checked).toBe(3);
    expect(scan.pending.map((e) => e.path).sort()).toEqual(['Interface/AddOns/My Addon/My Addon.toc', 'dbc/Spell.dbc']);
  });

  it('scan: the hash cache skips re-hashing, verify ignores it', async () => {
    const f = files();
    server = await startFakeServer({ files: f });
    const full = await write(tmp.dir, 'dbc/Spell.dbc', f.get('dbc/Spell.dbc')!);
    // A whole-second mtime can be restored exactly later (fractional timestamps do not survive a utimes round trip).
    const STAMP = 1_700_000_000;
    await fs.utimes(full, STAMP, STAMP);
    const entries = (await mkPatcher().p.fetchManifest()).filter((e) => e.path === 'dbc/Spell.dbc');
    const { p, cache } = mkPatcher();
    expect((await p.scan(entries, { verify: false })).pending).toHaveLength(0);
    const st = await fs.stat(path.join(tmp.dir, 'dbc/Spell.dbc'));
    expect(cache.get(tmp.dir, 'dbc/Spell.dbc', st.mtimeMs, st.size)).toBe(sha256(f.get('dbc/Spell.dbc')!));

    // Corrupt the content but keep size + mtime: a cached scan trusts it, verify catches it.
    await fs.writeFile(full, Buffer.from('SPELL DATA'));
    await fs.utimes(full, STAMP, STAMP);
    expect((await p.scan(entries, { verify: false })).pending).toHaveLength(0);
    expect((await p.scan(entries, { verify: true })).pending).toHaveLength(1);
  });

  it('scan reports hashing progress and can be cancelled', async () => {
    const f = files();
    server = await startFakeServer({ files: f });
    await write(tmp.dir, 'Data/patch-Z.mpq', f.get('Data/patch-Z.mpq')!);
    const { p, events, ctrl } = mkPatcher();
    const entries = await p.fetchManifest();
    await p.scan(entries, { verify: false });
    expect(events.some((e) => e.phase === 'hashing' && e.bytesTotal > 0)).toBe(true);
    ctrl.abort();
    await expect(p.scan(entries, { verify: true })).rejects.toBeInstanceOf(AbortedError);
  });
});

describe('Patcher: download', () => {
  it('downloads, verifies, renames atomically and leaves no .part files', async () => {
    const f = files();
    server = await startFakeServer({ files: f, token: TOKEN });
    const { p } = mkPatcher();
    const entries = await p.fetchManifest();
    const scan = await p.scan(entries, { verify: false });
    const res = await p.download(scan.pending);
    expect(res.failed).toEqual([]);
    expect(res.updated).toBe(3);
    for (const [rel, buf] of f) {
      expect(await fs.readFile(path.join(tmp.dir, ...rel.split('/')))).toEqual(buf);
    }
    const all = await fs.readdir(path.join(tmp.dir, 'Data'));
    expect(all).toEqual(['patch-Z.mpq']);
    // URL-encoded space in the addon path reached the server decoded.
    expect(server.requests.some((r) => r.path === 'Interface/AddOns/My Addon/My Addon.toc')).toBe(true);
    // Second pass: nothing pending, served from the hash cache.
    expect((await p.scan(entries, { verify: false })).pending).toHaveLength(0);
  });

  it('retries after a dropped connection and resumes from the .part', async () => {
    const f = files();
    server = await startFakeServer({ files: f, dropOnce: new Map([['Data/patch-Z.mpq', 100_000]]) });
    const entry = (await mkPatcher().p.fetchManifest()).filter((e) => e.path === 'Data/patch-Z.mpq');
    const { p } = mkPatcher();
    const res = await p.download(entry);
    expect(res.failed).toEqual([]);
    const gets = server.requests.filter((r) => r.path === 'Data/patch-Z.mpq');
    expect(gets).toHaveLength(2);
    expect(gets[0]?.range).toBeUndefined();
    expect(gets[1]?.range).toMatch(/^bytes=\d+-$/);
    expect(await fs.readFile(path.join(tmp.dir, 'Data/patch-Z.mpq'))).toEqual(f.get('Data/patch-Z.mpq'));
  });

  it('resumes a leftover .part when the sidecar matches this version', async () => {
    const f = files();
    server = await startFakeServer({ files: f });
    const buf = f.get('Data/patch-Z.mpq')!;
    await write(tmp.dir, 'Data/patch-Z.mpq.part', buf.subarray(0, 120_000));
    await write(tmp.dir, 'Data/patch-Z.mpq.part.json', JSON.stringify({ sha256: sha256(buf), size: buf.length }));
    const entry = (await mkPatcher().p.fetchManifest()).filter((e) => e.path === 'Data/patch-Z.mpq');
    const res = await mkPatcher().p.download(entry);
    expect(res.failed).toEqual([]);
    expect(server.requests.find((r) => r.path === 'Data/patch-Z.mpq')?.range).toBe('bytes=120000-');
    expect(await fs.readFile(path.join(tmp.dir, 'Data/patch-Z.mpq'))).toEqual(buf);
    expect(await exists(path.join(tmp.dir, 'Data/patch-Z.mpq.part.json'))).toBe(false);
  });

  it('resumes a .part larger than the 1 MiB read chunk (streamed prefix hash) and verifies a full-size .part', async () => {
    const big = randomBytes(3 * 1024 * 1024 + 12_345);
    const f = new Map<string, Buffer>([['Data/patch-Big.mpq', big]]);
    server = await startFakeServer({ files: f });
    const prefix = 2 * 1024 * 1024 + 777; // two full chunks plus a tail
    await write(tmp.dir, 'Data/patch-Big.mpq.part', big.subarray(0, prefix));
    await write(tmp.dir, 'Data/patch-Big.mpq.part.json', JSON.stringify({ sha256: sha256(big), size: big.length }));
    const entry = await mkPatcher().p.fetchManifest();
    const res = await mkPatcher().p.download(entry);
    expect(res.failed).toEqual([]);
    expect(server.requests.find((r) => r.path === 'Data/patch-Big.mpq')?.range).toBe(`bytes=${prefix}-`);
    expect(await fs.readFile(path.join(tmp.dir, 'Data/patch-Big.mpq'))).toEqual(big);

    // a complete multi-chunk .part is verified from disk with no request
    await fs.rm(path.join(tmp.dir, 'Data/patch-Big.mpq'));
    await write(tmp.dir, 'Data/patch-Big.mpq.part', big);
    await write(tmp.dir, 'Data/patch-Big.mpq.part.json', JSON.stringify({ sha256: sha256(big), size: big.length }));
    const before = server.requests.filter((r) => r.path === 'Data/patch-Big.mpq').length;
    const res2 = await mkPatcher().p.download(entry);
    expect(res2.failed).toEqual([]);
    expect(server.requests.filter((r) => r.path === 'Data/patch-Big.mpq')).toHaveLength(before);
    expect(await fs.readFile(path.join(tmp.dir, 'Data/patch-Big.mpq'))).toEqual(big);
  });

  it('does NOT resume a .part left by a different version of the file', async () => {
    const f = files();
    server = await startFakeServer({ files: f });
    const buf = f.get('Data/patch-Z.mpq')!;
    await write(tmp.dir, 'Data/patch-Z.mpq.part', randomBytes(120_000));
    await write(tmp.dir, 'Data/patch-Z.mpq.part.json', JSON.stringify({ sha256: 'f'.repeat(64), size: buf.length }));
    const entry = (await mkPatcher().p.fetchManifest()).filter((e) => e.path === 'Data/patch-Z.mpq');
    const res = await mkPatcher().p.download(entry);
    expect(res.failed).toEqual([]);
    expect(server.requests.find((r) => r.path === 'Data/patch-Z.mpq')?.range).toBeUndefined();
    expect(await fs.readFile(path.join(tmp.dir, 'Data/patch-Z.mpq'))).toEqual(buf);
  });

  it('verifies a .part that is already complete without downloading', async () => {
    const f = files();
    server = await startFakeServer({ files: f });
    const buf = f.get('Data/patch-Z.mpq')!;
    await write(tmp.dir, 'Data/patch-Z.mpq.part', buf);
    await write(tmp.dir, 'Data/patch-Z.mpq.part.json', JSON.stringify({ sha256: sha256(buf), size: buf.length }));
    const entry = (await mkPatcher().p.fetchManifest()).filter((e) => e.path === 'Data/patch-Z.mpq');
    const res = await mkPatcher().p.download(entry);
    expect(res.failed).toEqual([]);
    expect(server.requests.filter((r) => r.path === 'Data/patch-Z.mpq')).toHaveLength(0);
  });

  it('restarts from zero when the server ignores Range', async () => {
    const f = files();
    server = await startFakeServer({ files: f, ignoreRange: true });
    const buf = f.get('Data/patch-Z.mpq')!;
    await write(tmp.dir, 'Data/patch-Z.mpq.part', buf.subarray(0, 50_000));
    await write(tmp.dir, 'Data/patch-Z.mpq.part.json', JSON.stringify({ sha256: sha256(buf), size: buf.length }));
    const entry = (await mkPatcher().p.fetchManifest()).filter((e) => e.path === 'Data/patch-Z.mpq');
    const res = await mkPatcher().p.download(entry);
    expect(res.failed).toEqual([]);
    expect(await fs.readFile(path.join(tmp.dir, 'Data/patch-Z.mpq'))).toEqual(buf);
  });

  it('fails a file whose server content does not match the manifest, never installing it', async () => {
    const f = files();
    server = await startFakeServer({
      files: f,
      extra: (req, res) => {
        if (req.url === '/dbc/Spell.dbc') {
          res.end('spell DATA'); // same size as the real one, wrong content
          return true;
        }
        return false;
      },
    });
    const { p } = mkPatcher({ attempts: 2 });
    const entries = await p.fetchManifest();
    const res = await p.download(entries.filter((e) => e.path === 'dbc/Spell.dbc'));
    expect(res.updated).toBe(0);
    expect(res.failed).toHaveLength(1);
    expect(await exists(path.join(tmp.dir, 'dbc/Spell.dbc'))).toBe(false);
    expect(await exists(path.join(tmp.dir, 'dbc/Spell.dbc.part'))).toBe(false);
  });

  it('keeps the old file intact when a replacement fails', async () => {
    const f = files();
    server = await startFakeServer({
      files: f,
      extra: (req, res) => (req.url === '/dbc/Spell.dbc' ? (res.writeHead(404).end(), true) : false),
    });
    await write(tmp.dir, 'dbc/Spell.dbc', 'old content');
    const { p } = mkPatcher({ attempts: 1 });
    const entries = await p.fetchManifest();
    const res = await p.download(entries.filter((e) => e.path === 'dbc/Spell.dbc'));
    expect(res.failed).toHaveLength(1);
    expect(await fs.readFile(path.join(tmp.dir, 'dbc/Spell.dbc'), 'utf8')).toBe('old content');
  });

  it('a 401 mid-download aborts the whole run as an expired session', async () => {
    const f = files();
    server = await startFakeServer({ files: f, token: TOKEN });
    const entries = await mkPatcher().p.fetchManifest();
    const { p } = mkPatcher({ getToken: () => 'wrong' });
    await expect(p.download(entries)).rejects.toBeInstanceOf(SessionExpiredError);
  });

  it('cancelling keeps the .part and its sidecar for the next run', async () => {
    const big = randomBytes(2_000_000);
    server = await startFakeServer({
      files: new Map([['Data/big.mpq', big]]),
      extra: async (req, res) => {
        if (req.url !== '/Data/big.mpq') return false;
        res.writeHead(200, { 'Content-Length': big.length });
        res.write(big.subarray(0, 400_000));
        // Hold the rest back until the client gives up.
        await new Promise((r) => setTimeout(r, 400));
        res.destroy();
        return true;
      },
    });
    const { p, ctrl } = mkPatcher();
    const entries = (await p.fetchManifest()).filter((e) => e.path === 'Data/big.mpq');
    const run = p.download(entries);
    setTimeout(() => ctrl.abort(), 120);
    await expect(run).rejects.toBeInstanceOf(AbortedError);
    const part = await fs.stat(path.join(tmp.dir, 'Data/big.mpq.part'));
    expect(part.size).toBeGreaterThan(0);
    expect(await exists(path.join(tmp.dir, 'Data/big.mpq.part.json'))).toBe(true);
  });

  it('gives up on a stalled connection and retries', async () => {
    const data = Buffer.from('hello world');
    let calls = 0;
    server = await startFakeServer({
      files: new Map([['a.txt', data]]),
      extra: async (req, res) => {
        if (req.url !== '/a.txt') return false;
        calls++;
        if (calls === 1) {
          res.writeHead(200, { 'Content-Length': data.length });
          res.write(data.subarray(0, 3));
          return true; // never finishes
        }
        return false;
      },
    });
    const { p } = mkPatcher({ stallTimeoutMs: 150 });
    const entries = (await p.fetchManifest()).filter((e) => e.path === 'a.txt');
    const res = await p.download(entries);
    expect(res.failed).toEqual([]);
    expect(calls).toBeGreaterThanOrEqual(2);
    expect(await fs.readFile(path.join(tmp.dir, 'a.txt'))).toEqual(data);
  });

  it('downloads in parallel and reports progress to completion', async () => {
    const f = new Map<string, Buffer>();
    for (let i = 0; i < 6; i++) f.set(`Data/f${i}.bin`, randomBytes(50_000 + i));
    server = await startFakeServer({ files: f });
    const { p, events } = mkPatcher();
    const entries = await p.fetchManifest();
    const res = await p.download(entries);
    expect(res.updated).toBe(6);
    const last = [...events].reverse().find((e) => e.phase === 'downloading')!;
    expect(last.bytesDone).toBe(last.bytesTotal);
    expect(last.fileIndex).toBe(6);
  });
});
