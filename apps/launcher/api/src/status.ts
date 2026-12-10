import { readFile } from 'node:fs/promises';
import net from 'node:net';
import type { Config } from './config.js';
import { q, type Pool } from './db.js';

export function tcpProbe(host: string, port: number, timeoutMs: number): Promise<boolean> {
  return new Promise((resolve) => {
    const sock = net.connect({ host, port });
    let done = false;
    const finish = (up: boolean) => {
      if (done) return;
      done = true;
      sock.destroy();
      resolve(up);
    };
    sock.setTimeout(timeoutMs, () => finish(false));
    sock.once('connect', () => finish(true));
    sock.once('error', () => finish(false));
  });
}

export interface StatusView {
  authserver: { up: boolean };
  realms: Array<{ id: number; name: string; port: number; up: boolean; population: number }>;
  online: number;
  news: unknown[];
  updatedAt: string;
}

/** news.json may be a bare array or {news:[...]}; missing or malformed gives []. */
export async function readNews(file: string): Promise<unknown[]> {
  try {
    const parsed: unknown = JSON.parse(await readFile(file, 'utf8'));
    if (Array.isArray(parsed)) return parsed;
    if (parsed && typeof parsed === 'object' && Array.isArray((parsed as { news?: unknown }).news)) {
      return (parsed as { news: unknown[] }).news;
    }
  } catch {
    /* missing or malformed */
  }
  return [];
}

export class StatusService {
  private cache: { at: number; value: StatusView } | null = null;
  private inflight: Promise<StatusView> | null = null;

  constructor(
    private readonly pool: Pool,
    private readonly cfg: Config,
    private readonly now: () => number = Date.now,
  ) {}

  /** Cached for statusCacheMs: the endpoint is public, so it must not turn into a TCP-probe amplifier. */
  async get(): Promise<StatusView> {
    if (this.cache && this.now() - this.cache.at < this.cfg.statusCacheMs) return this.cache.value;
    this.inflight ??= this.build()
      .then((v) => {
        this.cache = { at: this.now(), value: v };
        return v;
      })
      .finally(() => {
        this.inflight = null;
      });
    return this.inflight;
  }

  private async build(): Promise<StatusView> {
    const cfg = this.cfg;
    const [realmRows] = await this.pool.query(
      `SELECT id, name, port, population FROM ${q(cfg.authDb)}.realmlist ORDER BY id`,
    );
    const realms = realmRows as Array<{ id: number; name: string; port: number; population: number }>;

    const [authUp, realmUp, online, news] = await Promise.all([
      tcpProbe(cfg.authHost, cfg.authPort, cfg.probeTimeoutMs),
      Promise.all(
        realms.map((r) => {
          const t = cfg.realmProbeMap.get(Number(r.id));
          return tcpProbe(t?.host ?? cfg.worldHost, t?.port ?? Number(r.port), cfg.probeTimeoutMs);
        }),
      ),
      this.countOnline(),
      readNews(cfg.newsFile),
    ]);

    return {
      authserver: { up: authUp },
      realms: realms.map((r, i) => ({
        id: Number(r.id),
        name: String(r.name),
        port: Number(r.port),
        up: realmUp[i]!,
        population: Number(r.population),
      })),
      online,
      news,
      updatedAt: new Date(this.now()).toISOString(),
    };
  }

  /** Online characters over every configured characters DB, excluding bot accounts. */
  private async countOnline(): Promise<number> {
    const cfg = this.cfg;
    let total = 0;
    for (const db of cfg.charDbs) {
      try {
        const [rows] = await this.pool.query(
          `SELECT COUNT(*) AS n FROM ${q(db)}.characters c
             JOIN ${q(cfg.authDb)}.account a ON a.id = c.account
            WHERE c.online = 1 AND a.username NOT LIKE ?`,
          [`${cfg.botAccountPrefix.replace(/[\\%_]/g, '\\$&')}%`],
        );
        total += Number((rows as Array<{ n: number }>)[0]!.n);
      } catch {
        /* a characters DB we cannot read counts as zero rather than failing the whole status call */
      }
    }
    return total;
  }
}
