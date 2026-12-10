import Fastify, { type FastifyInstance, type FastifyRequest } from 'fastify';
import { AccountService } from './accounts.js';
import type { Config } from './config.js';
import type { Pool } from './db.js';
import { ApiError, errors } from './errors.js';
import { LATEST_SCHEMA_VERSION } from './schema.js';
import { createSession, hashToken, parseBearer, resolveSession, revokeAccountSessions, revokeSession } from './sessions.js';
import { Lockout, RateLimiter } from './rateLimit.js';
import { StatusService } from './status.js';
import {
  checkLoginPassword,
  checkNewPassword,
  normalizeEmail,
  normalizeLoginUsername,
  normalizeUsername,
} from './validation.js';

export interface ServerDeps {
  pool: Pool;
  cfg: Config;
  now?: () => number;
}

function body(req: FastifyRequest): Record<string, unknown> {
  const b = req.body;
  if (b === null || typeof b !== 'object' || Array.isArray(b)) throw errors.invalidRequest('JSON object body expected');
  return b as Record<string, unknown>;
}

export function buildServer(deps: ServerDeps): FastifyInstance {
  const { pool, cfg } = deps;
  const now = deps.now ?? Date.now;
  const accounts = new AccountService(pool, cfg);
  const status = new StatusService(pool, cfg, now);

  const windowMs = cfg.ipLimitWindowSec * 1000;
  const limiters = {
    login: new RateLimiter(cfg.ipLimitMax, windowMs, now),
    register: new RateLimiter(cfg.ipLimitMax, windowMs, now),
    password: new RateLimiter(cfg.ipLimitMax, windowMs, now),
  };
  const lockout = new Lockout(cfg.lockoutMax, cfg.lockoutMinutes * 60_000, now);

  // /api/auth/check is hit once per patch file by Caddy: cache verdicts briefly (revocation lags up to this long).
  const checkCache = new Map<string, { ok: boolean; until: number }>();

  const app = Fastify({
    logger: { level: cfg.logLevel, redact: ['req.headers.authorization'] },
    trustProxy: cfg.trustedProxies.length > 0 ? cfg.trustedProxies : false,
    bodyLimit: 4096,
  });

  // Like the default JSON parser, but an empty body is `{}` (POST /api/logout is sent with no payload).
  app.addContentTypeParser('application/json', { parseAs: 'string' }, (_req, raw, done) => {
    const text = typeof raw === 'string' ? raw : raw.toString('utf8');
    if (text.trim() === '') return done(null, {});
    try {
      done(null, JSON.parse(text));
    } catch {
      done(Object.assign(new Error('Malformed JSON'), { statusCode: 400 }), undefined);
    }
  });

  app.addHook('onSend', async (_req, reply) => {
    reply.header('Cache-Control', 'no-store');
  });

  app.setErrorHandler((err, req, reply) => {
    if (err instanceof ApiError) {
      for (const [k, v] of Object.entries(err.headers)) reply.header(k, v);
      return reply.status(err.status).send({ error: err.message, code: err.code, ...err.extra });
    }
    const status = (err as { statusCode?: number }).statusCode;
    if (status !== undefined && status >= 400 && status < 500) {
      return reply.status(status).send({ error: 'Malformed request', code: 'invalid_request' });
    }
    req.log.error({ err }, 'unhandled error');
    return reply.status(500).send({ error: 'Internal error', code: 'internal' });
  });

  app.setNotFoundHandler((_req, reply) => reply.status(404).send({ error: 'Not found', code: 'not_found' }));

  const limit = (bucket: keyof typeof limiters, ip: string): void => {
    const wait = limiters[bucket].hit(ip);
    if (wait > 0) throw errors.rateLimited(wait);
  };

  const requireSession = async (req: FastifyRequest): Promise<{ token: string; accountId: number }> => {
    const token = parseBearer(req.headers.authorization);
    if (!token) throw errors.unauthorized();
    const accountId = await resolveSession(pool, cfg, token, req.ip);
    if (accountId === null) throw errors.unauthorized('Session expired');
    return { token, accountId };
  };

  app.get('/api/health', async (_req, reply) => {
    try {
      await pool.query('SELECT 1');
      return { ok: true, schema: LATEST_SCHEMA_VERSION };
    } catch {
      return reply.status(503).send({ error: 'Database unavailable', code: 'db_unavailable' });
    }
  });

  app.post('/api/register', async (req) => {
    limit('register', req.ip);
    const b = body(req);
    if (typeof b.inviteCode !== 'string' || b.inviteCode.trim() === '') {
      throw errors.invalidRequest('An invite code is required');
    }
    const username = normalizeUsername(b.username);
    const password = checkNewPassword(b.password);
    const email = normalizeEmail(b.email);
    const created = await accounts.register(b.inviteCode, username, password, email);
    const token = await createSession(pool, cfg, created.id, req.ip);
    const { id: _id, ...account } = created;
    req.log.info({ account: username }, 'account registered');
    return { token, account };
  });

  app.post('/api/login', async (req) => {
    limit('login', req.ip);
    const b = body(req);
    const username = normalizeLoginUsername(b.username);
    const password = checkLoginPassword(b.password);

    // Playerbot accounts have password = username; never a launcher session. No lockout count (nobody to protect).
    if (accounts.isBotAccount(username)) throw errors.invalidCredentials();

    const lockedFor = lockout.lockedFor(username);
    if (lockedFor > 0) throw errors.rateLimited(lockedFor, 'locked_out');

    const acct = await accounts.checkPassword(username, password);
    if (!acct) {
      lockout.fail(username);
      throw errors.invalidCredentials();
    }
    lockout.success(username);
    // Only revealed after the password is proven, so these cannot be used to probe for accounts.
    const ban = await accounts.getBan(acct.id);
    if (ban) throw errors.banned(ban.reason, ban.unbanDate);

    const token = await createSession(pool, cfg, acct.id, req.ip);
    const account = await accounts.getView(acct.id);
    return { token, account };
  });

  app.post('/api/logout', async (req) => {
    const token = parseBearer(req.headers.authorization);
    if (token) {
      await revokeSession(pool, cfg, token);
      checkCache.delete(hashToken(token).toString('hex'));
    }
    return { ok: true };
  });

  app.get('/api/me', async (req) => {
    const { accountId } = await requireSession(req);
    const account = await accounts.getView(accountId);
    if (!account) throw errors.unauthorized('Session expired');
    return account;
  });

  app.post('/api/password', async (req) => {
    limit('password', req.ip);
    const { token, accountId } = await requireSession(req);
    const b = body(req);
    if (typeof b.currentPassword !== 'string' || b.currentPassword === '') {
      throw errors.invalidRequest('currentPassword is required');
    }
    const newPassword = checkNewPassword(b.newPassword);
    const view = await accounts.getView(accountId);
    if (!view) throw errors.unauthorized('Session expired');
    if (view.banned) throw errors.banned(view.banned.reason, view.banned.unbanDate);

    const lockedFor = lockout.lockedFor(view.username);
    if (lockedFor > 0) throw errors.rateLimited(lockedFor, 'locked_out');
    try {
      await accounts.changePassword(accountId, b.currentPassword, newPassword);
    } catch (err) {
      if (err instanceof ApiError && err.code === 'wrong_password') lockout.fail(view.username);
      throw err;
    }
    lockout.success(view.username);
    await revokeAccountSessions(pool, cfg, accountId, token);
    return { ok: true };
  });

  app.get('/api/status', async () => status.get());

  app.get('/api/auth/check', async (req) => {
    const token = parseBearer(req.headers.authorization);
    if (!token) throw errors.unauthorized();
    const key = hashToken(token).toString('hex');
    const t = now();
    const hit = checkCache.get(key);
    if (hit && hit.until > t) {
      if (!hit.ok) throw errors.unauthorized();
      return { ok: true };
    }
    const accountId = await resolveSession(pool, cfg, token, req.ip);
    const ok = accountId !== null && (await accounts.isUsable(accountId));
    if (checkCache.size >= 10_000) checkCache.clear();
    checkCache.set(key, { ok, until: t + cfg.authCheckCacheMs });
    if (!ok) throw errors.unauthorized();
    return { ok: true };
  });

  return app;
}
