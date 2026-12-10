import http from 'node:http';
import type { AddressInfo } from 'node:net';
import { afterEach, describe, expect, it } from 'vitest';
import { ApiClient, httpErrorFrom, parseAccount, parseStatus } from '../src/main/api';
import { HttpError } from '../src/main/errors';

let server: http.Server | null = null;
afterEach(async () => {
  await new Promise<void>((r) => (server ? server.close(() => r()) : r()));
  server = null;
});

async function start(handler: http.RequestListener): Promise<ApiClient> {
  server = http.createServer(handler);
  await new Promise<void>((r) => server!.listen(0, '127.0.0.1', r));
  return new ApiClient({ baseUrl: `http://127.0.0.1:${(server.address() as AddressInfo).port}/` });
}

async function bodyOf(req: http.IncomingMessage): Promise<unknown> {
  let s = '';
  for await (const c of req) s += c;
  return s ? JSON.parse(s) : null;
}

describe('ApiClient', () => {
  it('logs in and parses the contract shape', async () => {
    const seen: unknown[] = [];
    const api = await start(async (req, res) => {
      seen.push(req.method, req.url, await bodyOf(req));
      res.setHeader('content-type', 'application/json');
      res.end(
        JSON.stringify({
          token: 'tok',
          account: { username: 'TEST', joindate: '2026-01-01T00:00:00Z', last_login: null },
        }),
      );
    });
    const r = await api.login('test', 'pw');
    expect(r.token).toBe('tok');
    expect(r.account.username).toBe('TEST');
    expect(seen).toEqual(['POST', '/api/login', { username: 'test', password: 'pw' }]);
  });

  it('sends the Bearer token and maps API errors (error + code + extras)', async () => {
    let auth: string | undefined;
    const api = await start((req, res) => {
      auth = req.headers['authorization'];
      res.statusCode = 403;
      res.end(JSON.stringify({ error: 'This account is banned', code: 'banned', reason: 'x', unbanDate: null }));
    });
    const err = await api.me('abc').catch((e) => e);
    expect(auth).toBe('Bearer abc');
    expect(err).toBeInstanceOf(HttpError);
    expect(err).toMatchObject({ status: 403, code: 'banned', message: 'This account is banned' });
    expect(err.extra.reason).toBe('x');
  });

  it('adds Retry-After on 429', async () => {
    const api = await start((_req, res) => {
      res.statusCode = 429;
      res.setHeader('Retry-After', '30');
      res.end('{"error":"slow down","code":"rate_limited"}');
    });
    const err = await api.login('a', 'b').catch((e) => e);
    expect(err.extra.retryAfter).toBe('30');
  });

  it('survives a non-JSON error body', async () => {
    const api = await start((_req, res) => {
      res.statusCode = 502;
      res.end('<html>bad gateway</html>');
    });
    const err = await api.status().catch((e) => e);
    expect(err).toMatchObject({ status: 502 });
    expect(err.message).toMatch(/server had a problem/);
  });

  it('rejects a login response with no token', async () => {
    const api = await start((_req, res) => res.end('{"account":{"username":"X"}}'));
    await expect(api.login('a', 'b')).rejects.toMatchObject({ code: 'bad_response' });
  });

  it('refuses redirects', async () => {
    const api = await start((_req, res) => {
      res.statusCode = 302;
      res.setHeader('Location', 'http://evil.example/');
      res.end();
    });
    await expect(api.status()).rejects.toBeTruthy();
  });
});

describe('response parsing', () => {
  it('parseAccount accepts a plain string and an object, and a ban object', () => {
    expect(parseAccount('BOB')).toMatchObject({ username: 'BOB' });
    expect(parseAccount({ username: 'A', banned: { reason: 'r', unbanDate: null } }).banned).toEqual({
      reason: 'r',
      unbanDate: null,
    });
    expect(() => parseAccount({})).toThrow(HttpError);
  });

  it('parseStatus tolerates the documented shape and odd news items', () => {
    const s = parseStatus({
      authserver: { up: true },
      realms: [{ id: 1, name: 'Classic', port: 8085, up: true, population: 0.5 }, { nope: 1 }],
      online: 7,
      news: [{ title: 'T', body: 'B', date: '2026-01-02' }, 'plain text', { title: '', body: '' }, 5],
      updatedAt: '2026-01-02T00:00:00Z',
    });
    expect(s.authserverUp).toBe(true);
    expect(s.realms).toEqual([{ id: 1, name: 'Classic', port: 8085, up: true }]);
    expect(s.online).toBe(7);
    expect(s.news.map((n) => n.body)).toEqual(['B', 'plain text']);
  });

  it('parseStatus copes with nothing', () => {
    expect(parseStatus(null)).toEqual({ authserverUp: null, realms: [], online: null, news: [], updatedAt: null });
  });

  it('httpErrorFrom reads the nested error shape', () => {
    expect(httpErrorFrom(400, { error: { message: 'nested', code: 'c' } })).toMatchObject({
      message: 'nested',
      code: 'c',
    });
    expect(httpErrorFrom(400, { message: 'flat' }).message).toBe('flat');
  });
});
