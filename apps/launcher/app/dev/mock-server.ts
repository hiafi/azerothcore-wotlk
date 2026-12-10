// Local stand-in for the account API, the patch server and the self-update feed. Dev and smoke tests only: it never
// talks to the real server.
import { createHash, randomBytes } from 'node:crypto';
import fs from 'node:fs/promises';
import http from 'node:http';
import type { AddressInfo } from 'node:net';
import path from 'node:path';

export interface MockOptions {
  /** Directory served as the patch root (manifest.txt is generated from it). */
  root: string;
  port?: number;
  /** Drop the first big download after this many bytes (exercises resume). */
  dropOnceAt?: number;
  /** Throttle file bodies to this many KB/s (0 = unthrottled). */
  speedKBps?: number;
  /** Launcher feed: version served at /launcher/version.json (exe is root/launcher/Launcher.exe). */
  feedVersion?: string;
  news?: unknown[];
}

export interface MockHandle {
  url: string;
  port: number;
  tokens: Set<string>;
  log: string[];
  close(): Promise<void>;
}

async function walk(dir: string, base = ''): Promise<string[]> {
  const out: string[] = [];
  for (const e of await fs.readdir(dir, { withFileTypes: true })) {
    const rel = base ? `${base}/${e.name}` : e.name;
    if (e.isDirectory()) out.push(...(await walk(path.join(dir, e.name), rel)));
    else if (e.isFile() && rel !== 'manifest.txt') out.push(rel);
  }
  return out.sort();
}

async function manifestFor(root: string): Promise<string> {
  const lines: string[] = [];
  for (const rel of await walk(root)) {
    const buf = await fs.readFile(path.join(root, rel));
    lines.push(`${rel}|${createHash('sha256').update(buf).digest('hex')}|${buf.length}`);
  }
  return lines.join('\n') + '\n';
}

function json(res: http.ServerResponse, status: number, body: unknown, headers: Record<string, string> = {}) {
  res.writeHead(status, { 'Content-Type': 'application/json', ...headers });
  res.end(JSON.stringify(body));
}

async function readJson(req: http.IncomingMessage): Promise<Record<string, unknown>> {
  let s = '';
  for await (const c of req) s += c;
  try {
    return s ? (JSON.parse(s) as Record<string, unknown>) : {};
  } catch {
    return {};
  }
}

export async function startMock(opts: MockOptions): Promise<MockHandle> {
  const tokens = new Set<string>();
  const log: string[] = [];
  const dropped = new Set<string>();
  let password = 'password';
  const account = { username: 'TEST', joindate: '2026-01-01T00:00:00.000Z', last_login: null as string | null };

  const server = http.createServer(async (req, res) => {
    const url = new URL(req.url ?? '/', 'http://x');
    const p = decodeURIComponent(url.pathname);
    log.push(`${req.method} ${p}${req.headers['range'] ? ` [${req.headers['range']}]` : ''}`);
    const bearer = /^Bearer (.+)$/.exec(req.headers['authorization'] ?? '')?.[1];
    const authed = bearer !== undefined && tokens.has(bearer);

    if (p.startsWith('/api/')) {
      const route = p.slice(5);
      if (route === 'health') return json(res, 200, { ok: true });
      if (route === 'status') {
        return json(res, 200, {
          authserver: { up: true },
          realms: [
            { id: 1, name: 'Classic', port: 8085, up: true, population: 0.3 },
            { id: 2, name: 'Freepick', port: 8086, up: false, population: 0 },
          ],
          online: 3,
          news: opts.news ?? [
            { title: 'Welcome', body: 'The mock server is running. Nothing here is real.', date: '2026-12-09' },
            { title: 'Patch notes', body: 'Fixed a thing.\nBroke another thing.', date: '2026-12-01' },
          ],
          updatedAt: new Date().toISOString(),
        });
      }
      if (route === 'login' && req.method === 'POST') {
        const b = await readJson(req);
        const user = String(b['username'] ?? '').toUpperCase();
        if (user === 'BANNED' && b['password'] === password) {
          return json(res, 403, {
            error: 'This account is banned',
            code: 'banned',
            reason: 'testing',
            unbanDate: null,
          });
        }
        if (user !== 'TEST' || b['password'] !== password) {
          return json(res, 401, { error: 'Invalid username or password', code: 'invalid_credentials' });
        }
        const token = randomBytes(16).toString('hex');
        tokens.add(token);
        return json(res, 200, { token, account });
      }
      if (route === 'register' && req.method === 'POST') {
        const b = await readJson(req);
        if (b['inviteCode'] !== 'WELCOME-TEST') {
          return json(res, 403, { error: 'That invite code is not valid or was already used', code: 'invalid_invite' });
        }
        const token = randomBytes(16).toString('hex');
        tokens.add(token);
        return json(res, 200, { token, account: { ...account, username: String(b['username']).toUpperCase() } });
      }
      if (!authed) return json(res, 401, { error: 'Not logged in', code: 'unauthorized' });
      if (route === 'me') return json(res, 200, account);
      if (route === 'logout') {
        tokens.delete(bearer);
        return json(res, 200, { ok: true });
      }
      if (route === 'password' && req.method === 'POST') {
        const b = await readJson(req);
        if (b['currentPassword'] !== password) {
          return json(res, 403, { error: 'Current password is incorrect', code: 'wrong_password' });
        }
        password = String(b['newPassword']);
        return json(res, 200, { ok: true });
      }
      return json(res, 404, { error: 'not found', code: 'not_found' });
    }

    // Self-update feed: no auth.
    if (p === '/launcher/version.json' || p === '/launcher/Launcher.exe') {
      const exe = path.join(opts.root, 'launcher', 'Launcher.exe');
      const buf = await fs.readFile(exe).catch(() => null);
      if (!buf || !opts.feedVersion) {
        res.writeHead(404).end();
        return;
      }
      if (p.endsWith('.json')) {
        return json(res, 200, {
          version: opts.feedVersion,
          sha256: createHash('sha256').update(buf).digest('hex'),
          size: buf.length,
        });
      }
      res.writeHead(200, { 'Content-Length': buf.length }).end(buf);
      return;
    }

    // Patch files: Bearer required, like the real Caddy forward_auth.
    if (!authed) {
      res.writeHead(401).end('unauthorized');
      return;
    }
    if (p === '/manifest.txt') {
      const body = await manifestFor(opts.root);
      res.writeHead(200, { 'Content-Type': 'text/plain', 'Content-Length': Buffer.byteLength(body) }).end(body);
      return;
    }
    const full = path.resolve(opts.root, '.' + p);
    if (!full.startsWith(path.resolve(opts.root) + path.sep)) {
      res.writeHead(403).end();
      return;
    }
    const buf = await fs.readFile(full).catch(() => null);
    if (!buf) {
      res.writeHead(404).end('not found');
      return;
    }
    const range = /^bytes=(\d+)-$/.exec(req.headers['range'] ?? '');
    const start = range ? Number(range[1]) : 0;
    if (range && start >= buf.length) {
      res.writeHead(416, { 'Content-Range': `bytes */${buf.length}` }).end();
      return;
    }
    const body = buf.subarray(start);
    res.writeHead(range ? 206 : 200, {
      'Content-Length': body.length,
      ...(range ? { 'Content-Range': `bytes ${start}-${buf.length - 1}/${buf.length}` } : {}),
    });
    const drop = !range && opts.dropOnceAt !== undefined && body.length > opts.dropOnceAt && !dropped.has(p);
    if (drop) dropped.add(p);
    const chunk = 64 * 1024;
    let sent = 0;
    const limit = drop ? (opts.dropOnceAt as number) : body.length;
    while (sent < limit) {
      if (res.destroyed) return;
      const piece = body.subarray(sent, Math.min(sent + chunk, limit));
      if (!res.write(piece)) await new Promise((r) => res.once('drain', r));
      sent += piece.length;
      if (opts.speedKBps) await new Promise((r) => setTimeout(r, (piece.length / 1024 / opts.speedKBps!) * 1000));
    }
    if (drop) {
      log.push(`cutting ${p}`);
      res.destroy();
    } else res.end();
  });

  await new Promise<void>((r) => server.listen(opts.port ?? 0, '127.0.0.1', r));
  const port = (server.address() as AddressInfo).port;
  return {
    url: `http://127.0.0.1:${port}`,
    port,
    tokens,
    log,
    close: () =>
      new Promise<void>((r) => {
        server.closeAllConnections();
        server.close(() => r());
      }),
  };
}

/** Writes a small sample patch root (a few files, one big enough to throttle or cut, one addon with a space). */
export async function makeSamplePatchRoot(root: string, opts: { bigBytes?: number } = {}): Promise<void> {
  const put = async (rel: string, data: Buffer | string) => {
    const f = path.join(root, ...rel.split('/'));
    await fs.mkdir(path.dirname(f), { recursive: true });
    await fs.writeFile(f, data);
  };
  await put('Data/patch-Z.mpq', randomBytes(opts.bigBytes ?? 3 * 1024 * 1024));
  await put('Data/enUS/patch-enUS-Z.mpq', randomBytes(200_000));
  await put('dbc/Spell.dbc', randomBytes(150_000));
  await put('Interface/AddOns/My Addon/My Addon.toc', '## Title: My Addon\n');
  await put('Interface/AddOns/My Addon/main.lua', 'print("hi")\n');
}
