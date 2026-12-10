export interface RealmProbeTarget {
  host: string;
  port?: number;
}

export interface Config {
  port: number;
  host: string;
  dbHost: string;
  dbPort: number;
  dbUser: string;
  dbPassword: string;
  dbAllowPublicKeyRetrieval: boolean;
  dbSsl: boolean;
  authDb: string;
  launcherDb: string;
  charDbs: string[];
  botAccountPrefix: string;
  authHost: string;
  authPort: number;
  worldHost: string;
  realmProbeMap: Map<number, RealmProbeTarget>;
  probeTimeoutMs: number;
  statusCacheMs: number;
  newsFile: string;
  trustedProxies: string[];
  expansion: number;
  sessionDays: number;
  ipLimitMax: number;
  ipLimitWindowSec: number;
  lockoutMax: number;
  lockoutMinutes: number;
  authCheckCacheMs: number;
  logLevel: string;
}

type Env = Record<string, string | undefined>;

function int(env: Env, key: string, def: number, min = 0): number {
  const raw = env[key];
  if (raw === undefined || raw === '') return def;
  const n = Number(raw);
  if (!Number.isInteger(n) || n < min) throw new Error(`${key} must be an integer >= ${min}, got "${raw}"`);
  return n;
}

function bool(env: Env, key: string, def: boolean): boolean {
  const raw = env[key];
  if (raw === undefined || raw === '') return def;
  if (/^(1|true|yes|on)$/i.test(raw)) return true;
  if (/^(0|false|no|off)$/i.test(raw)) return false;
  throw new Error(`${key} must be true or false, got "${raw}"`);
}

function list(env: Env, key: string, def: string[]): string[] {
  const raw = env[key];
  if (raw === undefined || raw.trim() === '') return def;
  return raw.split(',').map((s) => s.trim()).filter(Boolean);
}

const IDENT_RE = /^[A-Za-z0-9_]+$/;

function ident(value: string, key: string): string {
  if (!IDENT_RE.test(value)) throw new Error(`${key}: "${value}" is not a valid schema name`);
  return value;
}

/** REALM_PROBE_MAP="1=ac-worldserver:8085,2=ac-worldserver-freepick" -> realm id -> probe target. */
export function parseRealmProbeMap(raw: string | undefined): Map<number, RealmProbeTarget> {
  const out = new Map<number, RealmProbeTarget>();
  if (!raw || raw.trim() === '') return out;
  for (const entry of raw.split(',')) {
    const m = /^\s*(\d+)\s*=\s*([^:\s]+)(?::(\d+))?\s*$/.exec(entry);
    if (!m) throw new Error(`REALM_PROBE_MAP: cannot parse "${entry}" (expected id=host[:port])`);
    out.set(Number(m[1]), { host: m[2]!, port: m[3] ? Number(m[3]) : undefined });
  }
  return out;
}

export function loadConfig(env: Env = process.env): Config {
  const dbPassword = env.DB_PASSWORD ?? '';
  return {
    port: int(env, 'PORT', 8080, 1),
    host: env.HOST ?? '0.0.0.0',
    dbHost: env.DB_HOST ?? 'ac-database',
    dbPort: int(env, 'DB_PORT', 3306, 1),
    dbUser: env.DB_USER ?? 'launcher',
    dbPassword,
    dbAllowPublicKeyRetrieval: bool(env, 'DB_ALLOW_PUBLIC_KEY_RETRIEVAL', false),
    dbSsl: bool(env, 'DB_SSL', false),
    authDb: ident(env.AUTH_DB ?? 'acore_auth', 'AUTH_DB'),
    launcherDb: ident(env.LAUNCHER_DB ?? 'acore_launcher', 'LAUNCHER_DB'),
    charDbs: list(env, 'CHAR_DB', ['acore_characters']).map((d) => ident(d, 'CHAR_DB')),
    botAccountPrefix: env.BOT_ACCOUNT_PREFIX ?? 'RNDBOT',
    authHost: env.AUTH_HOST ?? 'ac-authserver',
    authPort: int(env, 'AUTH_PORT', 3724, 1),
    worldHost: env.WORLD_HOST ?? 'ac-worldserver',
    realmProbeMap: parseRealmProbeMap(env.REALM_PROBE_MAP),
    probeTimeoutMs: int(env, 'PROBE_TIMEOUT_MS', 1500, 50),
    statusCacheMs: int(env, 'STATUS_CACHE_MS', 10_000),
    newsFile: env.NEWS_FILE ?? '/data/news.json',
    trustedProxies: list(env, 'TRUSTED_PROXIES', []),
    expansion: int(env, 'EXPANSION', 2),
    sessionDays: int(env, 'SESSION_DAYS', 30, 1),
    ipLimitMax: int(env, 'IP_LIMIT_MAX', 10, 1),
    ipLimitWindowSec: int(env, 'IP_LIMIT_WINDOW_SEC', 60, 1),
    lockoutMax: int(env, 'LOCKOUT_MAX', 5, 1),
    lockoutMinutes: int(env, 'LOCKOUT_MINUTES', 15, 1),
    authCheckCacheMs: int(env, 'AUTH_CHECK_CACHE_MS', 15_000),
    logLevel: env.LOG_LEVEL ?? 'info',
  };
}
