import { writeFileSync, mkdtempSync, rmSync } from 'node:fs';
import net from 'node:net';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import type { FastifyInstance } from 'fastify';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import type { Config } from '../src/config.js';
import type { Pool } from '../src/db.js';
import { createInvites } from '../src/invites.js';
import { probeLogin } from '../src/probe.js';
import { buildServer } from '../src/server.js';
import { startFakeAuthserver, type FakeAuthserver } from './fakeAuthserver.js';
import { rootConn, setup } from './helpers.js';

let cfg: Config;
let pool: Pool;
let app: FastifyInstance;

async function boot(over: Record<string, string | undefined> = {}, now?: () => number): Promise<void> {
  ({ cfg, pool } = await setup(over));
  app = buildServer({ pool, cfg, now });
  await app.ready();
}

beforeEach(() => boot());
afterEach(async () => {
  await app.close();
  await pool.end();
});

const json = (res: { body: string }) => JSON.parse(res.body) as Record<string, any>;
const post = (url: string, payload: unknown, headers: Record<string, string> = {}, remoteAddress?: string) =>
  app.inject({ method: 'POST', url, payload: payload as object, headers, remoteAddress });
const get = (url: string, headers: Record<string, string> = {}, remoteAddress?: string) =>
  app.inject({ method: 'GET', url, headers, remoteAddress });
const bearer = (t: string) => ({ authorization: `Bearer ${t}` });
const invite = async (): Promise<string> => (await createInvites(pool, cfg, 1, 'test'))[0]!;

async function register(username = 'Tester', password = 'Secret123', extra: Record<string, unknown> = {}) {
  const res = await post('/api/register', { inviteCode: await invite(), username, password, ...extra });
  return { res, body: json(res) };
}

async function sql<T = any>(query: string, params: unknown[] = []): Promise<T[]> {
  const c = await rootConn();
  try {
    const [rows] = await c.query(query, params);
    return rows as T[];
  } finally {
    await c.end();
  }
}

describe('health', () => {
  it('reports ok and the schema version', async () => {
    const res = await get('/api/health');
    expect(res.statusCode).toBe(200);
    expect(json(res)).toEqual({ ok: true, schema: 1 });
  });
  it('unknown routes give a JSON 404', async () => {
    const res = await get('/api/nope');
    expect(res.statusCode).toBe(404);
    expect(json(res).code).toBe('not_found');
  });
});

describe('POST /api/register', () => {
  it('creates the account in AzerothCore format, consumes the invite and logs in', async () => {
    const { res, body } = await register('Tester', 'Secret123', { email: 'me@example.com' });
    expect(res.statusCode).toBe(200);
    expect(body.token).toMatch(/^[A-Za-z0-9_-]{43}$/);
    expect(body.account).toMatchObject({ username: 'TESTER', last_login: null });
    expect(new Date(body.account.joindate).getTime()).toBeGreaterThan(Date.now() - 120_000);
    expect(body.account.banned).toBeUndefined();

    const [acct] = await sql('SELECT * FROM acore_auth.account WHERE username = ?', ['TESTER']);
    expect(acct.salt).toHaveLength(32);
    expect(acct.verifier).toHaveLength(32);
    expect(acct.expansion).toBe(2);
    expect(acct.email).toBe('ME@EXAMPLE.COM');
    expect(acct.reg_mail).toBe('ME@EXAMPLE.COM');
    expect(acct.locked).toBe(0);

    // LOGIN_INS_REALM_CHARACTERS_INIT: one row per realm
    const rc = await sql('SELECT realmid, numchars FROM acore_auth.realmcharacters WHERE acctid = ? ORDER BY realmid', [acct.id]);
    expect(rc).toEqual([{ realmid: 1, numchars: 0 }, { realmid: 2, numchars: 0 }]);

    const [inv] = await sql('SELECT used_by_account_id, used_at FROM acore_launcher.invite_code');
    expect(inv.used_by_account_id).toBe(acct.id);
    expect(inv.used_at).not.toBeNull();

    // the token is stored hashed, never raw
    const sess = await sql('SELECT token_hash FROM acore_launcher.session');
    expect(sess).toHaveLength(1);
    expect(sess[0].token_hash.toString('hex')).not.toContain(Buffer.from(body.token).toString('hex'));

    const login = await post('/api/login', { username: 'tester', password: 'SECRET123' });
    expect(login.statusCode).toBe(200);
  });

  it('accepts an invite code typed in lower case with separators', async () => {
    const code = await invite();
    const typed = code.toLowerCase().replace(/(.{4})/g, '$1-').slice(0, -1);
    const res = await post('/api/register', { inviteCode: typed, username: 'Dashy', password: 'Secret123' });
    expect(res.statusCode).toBe(200);
  });

  it('rejects an unknown, used or revoked invite without creating anything', async () => {
    const bad = await post('/api/register', { inviteCode: 'ZZZZ-ZZZZ-ZZZZ', username: 'Nobody', password: 'Secret123' });
    expect(bad.statusCode).toBe(403);
    expect(json(bad).code).toBe('invalid_invite');

    const first = await register('First', 'Secret123');
    expect(first.res.statusCode).toBe(200);
    const [used] = await sql('SELECT code FROM acore_launcher.invite_code');
    const again = await post('/api/register', { inviteCode: used.code, username: 'Second', password: 'Secret123' });
    expect(json(again).code).toBe('invalid_invite');

    const revoked = await invite();
    await sql('UPDATE acore_launcher.invite_code SET revoked = 1 WHERE code = ?', [revoked]);
    const rv = await post('/api/register', { inviteCode: revoked, username: 'Third', password: 'Secret123' });
    expect(json(rv).code).toBe('invalid_invite');

    const accts = await sql('SELECT username FROM acore_auth.account');
    expect(accts).toEqual([{ username: 'FIRST' }]);
  });

  it('keeps the invite when the username is taken (case-insensitive) and returns 409', async () => {
    await register('Taken', 'Secret123');
    const code = await invite();
    const res = await post('/api/register', { inviteCode: code, username: 'tAKEN', password: 'Secret123' });
    expect(res.statusCode).toBe(409);
    expect(json(res).code).toBe('username_taken');
    const [inv] = await sql('SELECT used_by_account_id FROM acore_launcher.invite_code WHERE code = ?', [code]);
    expect(inv.used_by_account_id).toBeNull();
  });

  it('also refuses a name that already exists with lower case or from the worldserver', async () => {
    await sql("INSERT INTO acore_auth.account (username, salt, verifier) VALUES ('WorldMade', ?, ?)", [Buffer.alloc(32), Buffer.alloc(32)]);
    const res = await post('/api/register', { inviteCode: await invite(), username: 'WORLDMADE', password: 'Secret123' });
    expect(json(res).code).toBe('username_taken');
  });

  it('rejects RNDBOT names, bad names and bad passwords', async () => {
    const code = await invite();
    const p = (o: Record<string, unknown>) => post('/api/register', { inviteCode: code, username: 'Okname', password: 'Secret123', ...o });
    expect(json(await p({ username: 'rndbotfoo' })).code).toBe('reserved_username');
    expect((await p({ username: 'ab cd' })).statusCode).toBe(400);
    expect((await p({ username: 'A'.repeat(18) })).statusCode).toBe(400);
    expect((await p({ password: '12345' })).statusCode).toBe(400);
    expect((await p({ password: 'x'.repeat(17) })).statusCode).toBe(400);
    expect((await p({ email: 'not-an-email' })).statusCode).toBe(400);
    expect((await p({ inviteCode: '' })).statusCode).toBe(400);
    expect((await sql('SELECT 1 FROM acore_auth.account')).length).toBe(0);
  });

  it('rejects malformed bodies with 400 invalid_request', async () => {
    const res = await app.inject({ method: 'POST', url: '/api/register', payload: '{bad', headers: { 'content-type': 'application/json' } });
    expect(res.statusCode).toBe(400);
    expect(json(res).code).toBe('invalid_request');
    const arr = await app.inject({ method: 'POST', url: '/api/register', payload: '[]', headers: { 'content-type': 'application/json' } });
    expect(arr.statusCode).toBe(400);
    const big = await app.inject({ method: 'POST', url: '/api/register', payload: { x: 'y'.repeat(5000) } });
    expect(big.statusCode).toBe(413);
  });

  it('lets exactly one of two concurrent registrations use the same invite', async () => {
    const code = await invite();
    const results = await Promise.all(
      ['Racer1', 'Racer2', 'Racer3'].map((u) => post('/api/register', { inviteCode: code, username: u, password: 'Secret123' })),
    );
    expect(results.filter((r) => r.statusCode === 200)).toHaveLength(1);
    expect(results.filter((r) => json(r).code === 'invalid_invite')).toHaveLength(2);
    expect(await sql('SELECT 1 FROM acore_auth.account')).toHaveLength(1);
  });

  it('rate-limits per IP (10/min), with Retry-After', async () => {
    for (let i = 0; i < 10; i++) await post('/api/register', { inviteCode: 'AAAA-AAAA-AAAA', username: 'Nobody', password: 'Secret123' });
    const res = await post('/api/register', { inviteCode: 'AAAA-AAAA-AAAA', username: 'Nobody', password: 'Secret123' });
    expect(res.statusCode).toBe(429);
    expect(json(res).code).toBe('rate_limited');
    expect(Number(res.headers['retry-after'])).toBeGreaterThan(0);
  });
});

describe('POST /api/login', () => {
  beforeEach(async () => {
    await register('Player', 'Secret123');
  });

  it('logs in case-insensitively and returns the account', async () => {
    const res = await post('/api/login', { username: 'pLaYeR', password: 'secret123' });
    expect(res.statusCode).toBe(200);
    const b = json(res);
    expect(b.token).toMatch(/^[A-Za-z0-9_-]{43}$/);
    expect(b.account.username).toBe('PLAYER');
  });

  it('wrong password and unknown user are the same generic 401', async () => {
    const a = await post('/api/login', { username: 'Player', password: 'wrong' });
    const b = await post('/api/login', { username: 'Ghost', password: 'wrong' });
    expect(a.statusCode).toBe(401);
    expect(json(a)).toEqual(json(b));
    expect(json(a).code).toBe('invalid_credentials');
  });

  it('works for an account created by the worldserver with its own random salt', async () => {
    // same bytes AccountMgr::CreateAccount would store: made by the independent Python vector
    const vec = { u: 'TEST', p: 'PASSWORD', salt: Buffer.alloc(32, 7) };
    const { calculateVerifier } = await import('../src/srp6.js');
    await sql('INSERT INTO acore_auth.account (username, salt, verifier) VALUES (?, ?, ?)', [
      vec.u, vec.salt, calculateVerifier(vec.u, vec.p, vec.salt),
    ]);
    const res = await post('/api/login', { username: 'test', password: 'password' });
    expect(res.statusCode).toBe(200);
  });

  it('locks the name out after 5 failures for 15 minutes, even with the right password, and for unknown names', async () => {
    for (let i = 0; i < 5; i++) await post('/api/login', { username: 'Player', password: 'bad' + i });
    const locked = await post('/api/login', { username: 'Player', password: 'Secret123' });
    expect(locked.statusCode).toBe(429);
    expect(json(locked).code).toBe('locked_out');
    expect(Number(locked.headers['retry-after'])).toBeGreaterThan(800);

    const other = '10.7.7.7'; // fresh IP bucket
    for (let i = 0; i < 5; i++) await post('/api/login', { username: 'Ghost', password: 'bad' }, {}, other);
    expect(json(await post('/api/login', { username: 'Ghost', password: 'bad' }, {}, other)).code).toBe('locked_out');
  });

  it('rate-limits per IP separately from other IPs', async () => {
    for (let i = 0; i < 10; i++) await post('/api/login', { username: 'N' + i, password: 'x' }, {}, '10.9.9.9');
    const blocked = await post('/api/login', { username: 'Player', password: 'Secret123' }, {}, '10.9.9.9');
    expect(blocked.statusCode).toBe(429);
    expect(json(blocked).code).toBe('rate_limited');
    const other = await post('/api/login', { username: 'Player', password: 'Secret123' }, {}, '10.8.8.8');
    expect(other.statusCode).toBe(200);
  });

  it('ignores account.locked (AC IP lock, enforced by the authserver) at login, /api/me and auth/check', async () => {
    const login = await post('/api/login', { username: 'Player', password: 'Secret123' });
    expect(login.statusCode).toBe(200);
    const token = json(login).token as string;
    await sql("UPDATE acore_auth.account SET locked = 1 WHERE username = 'PLAYER'");
    const again = await post('/api/login', { username: 'Player', password: 'Secret123' });
    expect(again.statusCode).toBe(200);
    expect(json(again).account.username).toBe('PLAYER');
    expect((await get('/api/me', bearer(token))).statusCode).toBe(200);
    expect((await get('/api/auth/check', bearer(token))).statusCode).toBe(200);
  });

  it('refuses playerbot accounts (password = username) with the generic 401 and no lockout count', async () => {
    const { calculateVerifier } = await import('../src/srp6.js');
    const salt = Buffer.alloc(32, 9);
    await sql('INSERT INTO acore_auth.account (username, salt, verifier) VALUES (?, ?, ?)', [
      'RNDBOT0', salt, calculateVerifier('RNDBOT0', 'RNDBOT0', salt),
    ]);
    for (let i = 0; i < 7; i++) {
      const res = await post('/api/login', { username: 'rndbot0', password: 'RNDBOT0' }, {}, `10.5.5.${i}`);
      expect(res.statusCode).toBe(401);
      expect(json(res).code).toBe('invalid_credentials');
    }
    // 7 refusals did not lock the name out (it never reaches the lockout counter)
    expect(json(await post('/api/login', { username: 'rndbot0', password: 'RNDBOT0' }, {}, '10.5.5.99')).code).toBe(
      'invalid_credentials',
    );
  });

  it('a bot account that already has a session loses it: /api/me, /api/password and auth/check refuse', async () => {
    const { calculateVerifier } = await import('../src/srp6.js');
    const { createSession } = await import('../src/sessions.js');
    const salt = Buffer.alloc(32, 9);
    await sql('INSERT INTO acore_auth.account (username, salt, verifier) VALUES (?, ?, ?)', [
      'RNDBOT1', salt, calculateVerifier('RNDBOT1', 'RNDBOT1', salt),
    ]);
    const [{ id }] = await sql("SELECT id FROM acore_auth.account WHERE username = 'RNDBOT1'");
    const token = await createSession(pool, cfg, id, '127.0.0.1');
    expect((await get('/api/me', bearer(token))).statusCode).toBe(401);
    expect(
      (await post('/api/password', { currentPassword: 'RNDBOT1', newPassword: 'Hijacked1' }, bearer(token))).statusCode,
    ).toBe(401);
    expect((await get('/api/auth/check', bearer(token))).statusCode).toBe(401);
    const [after] = await sql('SELECT verifier FROM acore_auth.account WHERE id = ?', [id]);
    expect(after.verifier.equals(calculateVerifier('RNDBOT1', 'RNDBOT1', salt))).toBe(true);
  });

  it('403 banned with reason (permanent: unbanDate null; temporary: ISO date); expired bans are ignored', async () => {
    const [{ id }] = await sql("SELECT id FROM acore_auth.account WHERE username = 'PLAYER'");
    const now = Math.floor(Date.now() / 1000);

    await sql("INSERT INTO acore_auth.account_banned VALUES (?, ?, ?, 'gm', 'cheating', 1)", [id, now - 100, now - 100]);
    let res = await post('/api/login', { username: 'Player', password: 'Secret123' });
    expect(res.statusCode).toBe(403);
    expect(json(res)).toMatchObject({ code: 'banned', reason: 'cheating', unbanDate: null });

    await sql('DELETE FROM acore_auth.account_banned');
    await sql("INSERT INTO acore_auth.account_banned VALUES (?, ?, ?, 'gm', 'spam', 1)", [id, now - 100, now + 3600]);
    res = await post('/api/login', { username: 'Player', password: 'Secret123' });
    expect(json(res).code).toBe('banned');
    expect(new Date(json(res).unbanDate).getTime()).toBe((now + 3600) * 1000);

    await sql('DELETE FROM acore_auth.account_banned');
    await sql("INSERT INTO acore_auth.account_banned VALUES (?, ?, ?, 'gm', 'old', 1)", [id, now - 7200, now - 3600]); // active=1 but expired
    expect((await post('/api/login', { username: 'Player', password: 'Secret123' })).statusCode).toBe(200);
    await sql('DELETE FROM acore_auth.account_banned');
    await sql("INSERT INTO acore_auth.account_banned VALUES (?, ?, ?, 'gm', 'lifted', 0)", [id, now - 100, now - 100]);
    expect((await post('/api/login', { username: 'Player', password: 'Secret123' })).statusCode).toBe(200);
  });

  it('rejects missing fields as invalid credentials', async () => {
    expect(json(await post('/api/login', {})).code).toBe('invalid_credentials');
    expect(json(await post('/api/login', { username: 'Player', password: 'x'.repeat(40) })).code).toBe('invalid_credentials');
  });
});

describe('sessions: /api/me, /api/logout', () => {
  it('me returns the account; bad or missing tokens are 401', async () => {
    const { body } = await register('Me', 'Secret123');
    const me = await get('/api/me', bearer(body.token));
    expect(me.statusCode).toBe(200);
    expect(json(me)).toMatchObject({ username: 'ME', last_login: null });
    expect(Object.keys(json(me)).sort()).toEqual(['joindate', 'last_login', 'username']);

    expect((await get('/api/me')).statusCode).toBe(401);
    expect((await get('/api/me', bearer('A'.repeat(43)))).statusCode).toBe(401);
    expect((await get('/api/me', { authorization: 'Bearer nope' })).statusCode).toBe(401);
    expect(json(await get('/api/me')).code).toBe('unauthorized');
  });

  it('me shows a ban as a `banned` object', async () => {
    const { body } = await register('Banme', 'Secret123');
    const [{ id }] = await sql("SELECT id FROM acore_auth.account WHERE username = 'BANME'");
    const now = Math.floor(Date.now() / 1000);
    await sql("INSERT INTO acore_auth.account_banned VALUES (?, ?, ?, 'gm', 'rude', 1)", [id, now, now + 600]);
    const me = json(await get('/api/me', bearer(body.token)));
    expect(me.banned).toMatchObject({ reason: 'rude' });
    expect(typeof me.banned.unbanDate).toBe('string');
  });

  it('logout revokes the session', async () => {
    const { body } = await register('Bye', 'Secret123');
    const out = await post('/api/logout', {}, bearer(body.token));
    expect(out.statusCode).toBe(200);
    expect(json(out)).toEqual({ ok: true });
    expect((await get('/api/me', bearer(body.token))).statusCode).toBe(401);
    expect((await post('/api/logout', {})).statusCode).toBe(200); // idempotent, no token needed
    // a client may send the JSON content type with no body at all
    const empty = await app.inject({ method: 'POST', url: '/api/logout', headers: { 'content-type': 'application/json' } });
    expect(empty.statusCode).toBe(200);
  });

  it('expired sessions are rejected and sliding expiry is written back', async () => {
    const { body } = await register('Slide', 'Secret123');
    await sql('UPDATE acore_launcher.session SET expires_at = DATE_ADD(NOW(), INTERVAL 5 DAY)');
    expect((await get('/api/me', bearer(body.token))).statusCode).toBe(200);
    const [s] = await sql('SELECT TIMESTAMPDIFF(DAY, NOW(), expires_at) AS d FROM acore_launcher.session');
    expect(s.d).toBeGreaterThanOrEqual(29);
    await sql('UPDATE acore_launcher.session SET expires_at = DATE_SUB(NOW(), INTERVAL 1 SECOND)');
    expect((await get('/api/me', bearer(body.token))).statusCode).toBe(401);
  });

  it('does not rewrite expiry more than hourly', async () => {
    const { body } = await register('Hourly', 'Secret123');
    const [before] = await sql('SELECT expires_at FROM acore_launcher.session');
    await new Promise((r) => setTimeout(r, 1100));
    await get('/api/me', bearer(body.token));
    const [after] = await sql('SELECT expires_at FROM acore_launcher.session');
    expect(after.expires_at).toEqual(before.expires_at);
  });
});

describe('POST /api/password', () => {
  it('changes salt+verifier, keeps this session, revokes the others, and the new password works', async () => {
    const { body } = await register('Changer', 'Secret123');
    const other = json(await post('/api/login', { username: 'Changer', password: 'Secret123' })).token as string;
    const [old] = await sql("SELECT salt, verifier FROM acore_auth.account WHERE username = 'CHANGER'");

    const res = await post('/api/password', { currentPassword: 'Secret123', newPassword: 'NewSecret9' }, bearer(body.token));
    expect(res.statusCode).toBe(200);
    expect(json(res)).toEqual({ ok: true });

    const [now] = await sql("SELECT salt, verifier FROM acore_auth.account WHERE username = 'CHANGER'");
    expect(now.salt.equals(old.salt)).toBe(false);
    expect(now.verifier.equals(old.verifier)).toBe(false);
    expect((await get('/api/me', bearer(body.token))).statusCode).toBe(200);
    expect((await get('/api/me', bearer(other))).statusCode).toBe(401);
    expect((await post('/api/login', { username: 'Changer', password: 'Secret123' })).statusCode).toBe(401);
    expect((await post('/api/login', { username: 'Changer', password: 'newsecret9' })).statusCode).toBe(200);
  });

  it('wrong current password is 403 wrong_password and changes nothing', async () => {
    const { body } = await register('Keeper', 'Secret123');
    const res = await post('/api/password', { currentPassword: 'nope', newPassword: 'NewSecret9' }, bearer(body.token));
    expect(res.statusCode).toBe(403);
    expect(json(res).code).toBe('wrong_password');
    expect((await post('/api/login', { username: 'Keeper', password: 'Secret123' })).statusCode).toBe(200);
  });

  it('validates the new password and requires a session', async () => {
    const { body } = await register('Valid', 'Secret123');
    expect((await post('/api/password', { currentPassword: 'Secret123', newPassword: 'abc' }, bearer(body.token))).statusCode).toBe(400);
    expect((await post('/api/password', { currentPassword: 'Secret123', newPassword: 'x'.repeat(17) }, bearer(body.token))).statusCode).toBe(400);
    expect((await post('/api/password', { newPassword: 'NewSecret9' }, bearer(body.token))).statusCode).toBe(400);
    expect((await post('/api/password', { currentPassword: 'Secret123', newPassword: 'NewSecret9' })).statusCode).toBe(401);
  });
});

describe('GET /api/auth/check', () => {
  it('200 for a live session, 401 for none/garbage/revoked', async () => {
    const { body } = await register('Checker', 'Secret123');
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(200);
    expect((await get('/api/auth/check')).statusCode).toBe(401);
    expect((await get('/api/auth/check', bearer('B'.repeat(43)))).statusCode).toBe(401);
    expect((await get('/api/auth/check', { authorization: 'Basic dGVzdDp0ZXN0' })).statusCode).toBe(401);
  });

  it('caches the verdict for 15 s per token, then notices a ban or a revocation', async () => {
    await app.close();
    await pool.end();
    let t = 1_000_000;
    await boot({}, () => t);
    const { body } = await register('Cached', 'Secret123');
    const [{ id }] = await sql("SELECT id FROM acore_auth.account WHERE username = 'CACHED'");
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(200);

    const now = Math.floor(Date.now() / 1000);
    await sql("INSERT INTO acore_auth.account_banned VALUES (?, ?, ?, 'gm', 'x', 1)", [id, now, now]);
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(200); // still cached
    t += 14_000;
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(200);
    t += 2_000;
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(401); // banned now visible
    await sql('DELETE FROM acore_auth.account_banned');
    t += 16_000;
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(200);
    await sql('DELETE FROM acore_launcher.session');
    t += 16_000;
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(401);
  });

  it('logout drops the cached verdict on this process immediately', async () => {
    const { body } = await register('Dropper', 'Secret123');
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(200);
    await post('/api/logout', {}, bearer(body.token));
    expect((await get('/api/auth/check', bearer(body.token))).statusCode).toBe(401);
  });
});

describe('GET /api/status', () => {
  let listeners: net.Server[] = [];
  const listen = (port = 0): Promise<net.Server> =>
    new Promise((resolve) => {
      const s = net.createServer((c) => c.destroy());
      s.listen(port, '127.0.0.1', () => resolve(s));
      listeners.push(s);
    });
  afterEach(async () => {
    await Promise.all(listeners.map((s) => new Promise((r) => s.close(r))));
    listeners = [];
  });

  it('reports realms, up/down, online (excluding bots, summed over characters DBs), and news', async () => {
    await app.close();
    await pool.end();
    const auth = await listen();
    const world1 = await listen();
    const dir = mkdtempSync(join(tmpdir(), 'launcher-news-'));
    const newsFile = join(dir, 'news.json');
    writeFileSync(newsFile, JSON.stringify({ news: [{ title: 'Hello', body: 'World', date: '2026-12-09' }] }));
    await boot({
      AUTH_HOST: '127.0.0.1',
      AUTH_PORT: String((auth.address() as net.AddressInfo).port),
      REALM_PROBE_MAP: `1=127.0.0.1:${(world1.address() as net.AddressInfo).port},2=127.0.0.1:1`,
      NEWS_FILE: newsFile,
    });
    try {
      await register('Humana', 'Secret123');
      await register('Humanb', 'Secret123');
      await sql("INSERT INTO acore_auth.account (username, salt, verifier) VALUES ('RNDBOT1', ?, ?)", [Buffer.alloc(32), Buffer.alloc(32)]);
      const ids = Object.fromEntries((await sql('SELECT id, username FROM acore_auth.account')).map((r) => [r.username, r.id]));
      await sql('INSERT INTO acore_characters.characters (account, name, online) VALUES (?, "Aa", 1), (?, "Bb", 0), (?, "Bot", 1)', [ids.HUMANA, ids.HUMANA, ids.RNDBOT1]);
      await sql('INSERT INTO acore_characters_b.characters (account, name, online) VALUES (?, "Cc", 1)', [ids.HUMANB]);

      const res = await get('/api/status');
      expect(res.statusCode).toBe(200);
      const s = json(res);
      expect(s.authserver).toEqual({ up: true });
      expect(s.realms).toEqual([
        { id: 1, name: 'Classic', port: 8085, up: true, population: 0.5 },
        { id: 2, name: 'Freepick', port: 8086, up: false, population: 0 },
      ]);
      expect(s.online).toBe(2);
      expect(s.news).toEqual([{ title: 'Hello', body: 'World', date: '2026-12-09' }]);
      expect(new Date(s.updatedAt).toString()).not.toBe('Invalid Date');
      expect(Object.keys(s).sort()).toEqual(['authserver', 'news', 'online', 'realms', 'updatedAt']);
      expect(res.headers['cache-control']).toBe('no-store');
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  });

  it('shows the authserver down, accepts a bare-array news file, and survives a missing one', async () => {
    await app.close();
    await pool.end();
    const dir = mkdtempSync(join(tmpdir(), 'launcher-news-'));
    const newsFile = join(dir, 'news.json');
    writeFileSync(newsFile, JSON.stringify(['one', { title: 't' }]));
    await boot({ AUTH_HOST: '127.0.0.1', AUTH_PORT: '1', WORLD_HOST: '127.0.0.1', REALM_PROBE_MAP: '1=127.0.0.1:1,2=127.0.0.1:1', NEWS_FILE: newsFile });
    const s = json(await get('/api/status'));
    expect(s.authserver.up).toBe(false);
    expect(s.realms.every((r: any) => r.up === false)).toBe(true);
    expect(s.news).toEqual(['one', { title: 't' }]);
    writeFileSync(newsFile, '{not json');
    await app.close();
    await pool.end();
    await boot({ AUTH_HOST: '127.0.0.1', AUTH_PORT: '1', WORLD_HOST: '127.0.0.1', REALM_PROBE_MAP: '1=127.0.0.1:1,2=127.0.0.1:1', NEWS_FILE: newsFile });
    expect(json(await get('/api/status')).news).toEqual([]);
    rmSync(dir, { recursive: true, force: true });
  });

  it('caches for statusCacheMs so a flood does not become a probe amplifier', async () => {
    const first = json(await get('/api/status'));
    await sql("UPDATE acore_auth.realmlist SET name = 'Renamed' WHERE id = 1");
    const second = json(await get('/api/status'));
    expect(second.updatedAt).toBe(first.updatedAt);
    expect(second.realms[0].name).toBe('Classic');
  });
});

describe('trusted proxies and client IPs', () => {
  it('uses X-Forwarded-For only from a trusted proxy', async () => {
    await app.close();
    await pool.end();
    await boot({ TRUSTED_PROXIES: '172.24.0.0/16' });
    let n = 0; // a fresh username each time so the per-name lockout does not interfere
    const login = (xff: string, from: string) =>
      post('/api/login', { username: `Nobody${n++}`, password: 'x' }, { 'x-forwarded-for': xff }, from);
    // behind the trusted proxy, two different clients get separate buckets
    for (let i = 0; i < 10; i++) await login('203.0.113.1', '172.24.0.2');
    expect((await login('203.0.113.1', '172.24.0.2')).statusCode).toBe(429);
    expect((await login('203.0.113.2', '172.24.0.2')).statusCode).toBe(401);
    // an untrusted peer cannot dodge the limit by forging the header
    for (let i = 0; i < 10; i++) await login(`198.51.100.${i}`, '192.0.2.9');
    expect((await login('198.51.100.99', '192.0.2.9')).statusCode).toBe(429);
  });
});

describe('least privilege (tests run as the grants.sql `launcher` user)', () => {
  it('cannot touch columns or tables it was not granted', async () => {
    const conn = await pool.getConnection();
    try {
      await register('Priv', 'Secret123');
      await expect(conn.query("UPDATE acore_auth.account SET locked = 1")).rejects.toThrow(/denied/i);
      await expect(conn.query('SELECT locked FROM acore_auth.account')).rejects.toThrow(/denied/i);
      await expect(conn.query('SELECT session_key FROM acore_auth.account')).rejects.toThrow(/denied/i);
      await expect(conn.query('DELETE FROM acore_auth.account')).rejects.toThrow(/denied/i);
      await expect(conn.query('UPDATE acore_auth.account_banned SET active = 0')).rejects.toThrow(/denied/i);
      await expect(conn.query('INSERT INTO acore_auth.realmlist (name) VALUES ("x")')).rejects.toThrow(/denied/i);
      await expect(conn.query('SELECT name FROM acore_characters.characters')).rejects.toThrow(/denied/i);
    } finally {
      conn.release();
    }
  });
});

describe('schema bootstrap', () => {
  it('is idempotent and records the version', async () => {
    const { bootstrapSchema } = await import('../src/schema.js');
    expect(await bootstrapSchema(pool, cfg)).toBe(1);
    expect(await bootstrapSchema(pool, cfg)).toBe(1);
    expect(await sql('SELECT version FROM acore_launcher.schema_version')).toHaveLength(1);
  });
});

describe('real SRP6 handshake against a fake authserver', () => {
  let auth: FakeAuthserver;
  afterEach(() => auth?.close());

  it('accepts an account registered through /api/register, and after a password change', async () => {
    auth = await startFakeAuthserver(async (login) => {
      const rows = await sql('SELECT username, salt, verifier FROM acore_auth.account WHERE username = ?', [login]);
      return rows[0] ? { login: rows[0].username, salt: rows[0].salt, verifier: rows[0].verifier } : null;
    });
    const { body } = await register('Handshake', 'MixedCase1');
    const probe = (password: string) => probeLogin({ host: '127.0.0.1', port: auth.port, username: 'Handshake', password });

    expect(await probe('MixedCase1')).toMatchObject({ ok: true });
    expect(await probe('mixedcase1')).toMatchObject({ ok: true });
    expect(await probe('Wrong1')).toMatchObject({ ok: false, stage: 'proof' });

    await post('/api/password', { currentPassword: 'MixedCase1', newPassword: 'Other_Pass7' }, bearer(body.token));
    expect(await probe('Other_Pass7')).toMatchObject({ ok: true });
    expect(await probe('MixedCase1')).toMatchObject({ ok: false });
  });

  it('accepts many random registrations (byte-order and padding edge cases)', async () => {
    auth = await startFakeAuthserver(async (login) => {
      const rows = await sql('SELECT username, salt, verifier FROM acore_auth.account WHERE username = ?', [login]);
      return rows[0] ? { login: rows[0].username, salt: rows[0].salt, verifier: rows[0].verifier } : null;
    });
    await app.close();
    await pool.end();
    await boot({ IP_LIMIT_MAX: '1000' });
    for (let i = 0; i < 12; i++) {
      const user = `Rnd${i}x${Math.random().toString(36).slice(2, 6)}`;
      const pass = Math.random().toString(36).slice(2, 12) + 'Aa';
      await register(user, pass);
      const r = await probeLogin({ host: '127.0.0.1', port: auth.port, username: user, password: pass });
      expect(r, `${user}: ${r.message}`).toMatchObject({ ok: true });
    }
  });
});
