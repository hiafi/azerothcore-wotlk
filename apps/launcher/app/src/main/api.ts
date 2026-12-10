import type { AccountView, NewsItem, RealmView, StatusView } from '../shared/types';
import { HttpError } from './errors';

export interface LoginResult {
  token: string;
  account: AccountView;
}

type FetchFn = typeof fetch;

export interface ApiClientOptions {
  baseUrl: string;
  fetchImpl?: FetchFn;
  timeoutMs?: number;
}

function str(v: unknown): string | null {
  return typeof v === 'string' ? v : null;
}

export function parseAccount(raw: unknown): AccountView {
  if (typeof raw === 'string') return { username: raw, joindate: null, last_login: null };
  const o = (raw ?? {}) as Record<string, unknown>;
  const username = str(o['username']);
  if (!username) throw new HttpError(502, 'The server sent an unexpected response.', 'bad_response');
  const bannedRaw = o['banned'];
  let banned: AccountView['banned'] = null;
  if (bannedRaw && typeof bannedRaw === 'object') {
    const b = bannedRaw as Record<string, unknown>;
    banned = { ...(str(b['reason']) ? { reason: str(b['reason']) as string } : {}), unbanDate: str(b['unbanDate']) };
  } else if (bannedRaw === true) {
    banned = {};
  }
  return { username, joindate: str(o['joindate']), last_login: str(o['last_login']), banned };
}

function parseNewsItem(raw: unknown): NewsItem | null {
  if (typeof raw === 'string') return raw.trim() ? { title: '', body: raw, date: null } : null;
  if (!raw || typeof raw !== 'object') return null;
  const o = raw as Record<string, unknown>;
  const body = str(o['body']) ?? str(o['text']) ?? str(o['content']) ?? str(o['message']) ?? '';
  const title = str(o['title']) ?? '';
  if (!title && !body) return null;
  return { title, body, date: str(o['date']) ?? str(o['created']) ?? str(o['time']) };
}

export function parseStatus(raw: unknown): StatusView {
  const o = (raw ?? {}) as Record<string, unknown>;
  const auth = o['authserver'] as { up?: unknown } | undefined;
  const realms: RealmView[] = [];
  if (Array.isArray(o['realms'])) {
    for (const r of o['realms']) {
      const x = (r ?? {}) as Record<string, unknown>;
      if (typeof x['name'] !== 'string') continue;
      realms.push({
        id: typeof x['id'] === 'number' ? x['id'] : realms.length + 1,
        name: x['name'],
        port: typeof x['port'] === 'number' ? x['port'] : null,
        up: x['up'] === true,
      });
    }
  }
  const news: NewsItem[] = [];
  if (Array.isArray(o['news'])) {
    for (const n of o['news']) {
      const item = parseNewsItem(n);
      if (item) news.push(item);
    }
  }
  return {
    authserverUp: typeof auth?.up === 'boolean' ? auth.up : null,
    realms,
    online: typeof o['online'] === 'number' ? o['online'] : null,
    news,
    updatedAt: str(o['updatedAt']),
  };
}

export class ApiClient {
  private readonly base: string;
  private readonly fetchImpl: FetchFn;
  private readonly timeoutMs: number;

  constructor(opts: ApiClientOptions) {
    this.base = opts.baseUrl.replace(/\/+$/, '');
    this.fetchImpl = opts.fetchImpl ?? fetch;
    this.timeoutMs = opts.timeoutMs ?? 15000;
  }

  private async request(method: string, path: string, opts: { body?: unknown; token?: string | null } = {}) {
    const headers: Record<string, string> = { Accept: 'application/json' };
    if (opts.body !== undefined) headers['Content-Type'] = 'application/json';
    if (opts.token) headers['Authorization'] = `Bearer ${opts.token}`;
    const res = await this.fetchImpl(`${this.base}${path}`, {
      method,
      headers,
      redirect: 'error',
      signal: AbortSignal.timeout(this.timeoutMs),
      ...(opts.body !== undefined ? { body: JSON.stringify(opts.body) } : {}),
    });
    let json: unknown = null;
    const text = await res.text();
    if (text) {
      try {
        json = JSON.parse(text);
      } catch {
        json = null;
      }
    }
    if (!res.ok) throw httpErrorFrom(res.status, json, res.headers.get('retry-after'));
    return json;
  }

  async login(username: string, password: string): Promise<LoginResult> {
    return parseLoginResult(await this.request('POST', '/api/login', { body: { username, password } }));
  }

  async register(inviteCode: string, username: string, password: string, email?: string): Promise<LoginResult> {
    const body: Record<string, string> = { inviteCode, username, password };
    if (email) body['email'] = email;
    return parseLoginResult(await this.request('POST', '/api/register', { body }));
  }

  async logout(token: string): Promise<void> {
    await this.request('POST', '/api/logout', { token });
  }

  async me(token: string): Promise<AccountView> {
    return parseAccount(await this.request('GET', '/api/me', { token }));
  }

  async changePassword(token: string, currentPassword: string, newPassword: string): Promise<void> {
    await this.request('POST', '/api/password', { token, body: { currentPassword, newPassword } });
  }

  async status(): Promise<StatusView> {
    return parseStatus(await this.request('GET', '/api/status'));
  }
}

function parseLoginResult(json: unknown): LoginResult {
  const o = (json ?? {}) as Record<string, unknown>;
  const token = str(o['token']);
  if (!token) throw new HttpError(502, 'The server sent an unexpected response.', 'bad_response');
  return { token, account: parseAccount(o['account']) };
}

/** Builds an HttpError from an error body. Tolerates `{error, code}`, `{error:{message}}` and `{message}`. */
export function httpErrorFrom(status: number, json: unknown, retryAfter?: string | null): HttpError {
  const o = (json && typeof json === 'object' ? json : {}) as Record<string, unknown>;
  let message: string | null = null;
  const err = o['error'];
  if (typeof err === 'string') message = err;
  else if (err && typeof err === 'object') message = str((err as Record<string, unknown>)['message']);
  message ??= str(o['message']);
  const code =
    str(o['code']) ?? (err && typeof err === 'object' ? str((err as Record<string, unknown>)['code']) : null);
  const extra: Record<string, unknown> = {};
  for (const [k, v] of Object.entries(o)) if (k !== 'error' && k !== 'code' && k !== 'message') extra[k] = v;
  if (retryAfter) extra['retryAfter'] = retryAfter;
  return new HttpError(status, message ?? defaultMessage(status), code ?? undefined, extra);
}

function defaultMessage(status: number): string {
  if (status === 401) return 'Not logged in.';
  if (status === 429) return 'Too many attempts. Try again in a few minutes.';
  if (status >= 500) return 'The server had a problem. Try again later.';
  return `The server refused the request (${status}).`;
}
