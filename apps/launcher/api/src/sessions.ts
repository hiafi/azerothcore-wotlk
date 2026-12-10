import { createHash, randomBytes } from 'node:crypto';
import type { Config } from './config.js';
import { q, type Pool } from './db.js';

const TOKEN_RE = /^[A-Za-z0-9_-]{43}$/;

export function hashToken(token: string): Buffer {
  return createHash('sha256').update(token, 'utf8').digest();
}

export function newToken(): string {
  return randomBytes(32).toString('base64url');
}

export function parseBearer(header: unknown): string | null {
  if (typeof header !== 'string') return null;
  const m = /^Bearer ([^\s]+)$/i.exec(header.trim());
  if (!m || !TOKEN_RE.test(m[1]!)) return null;
  return m[1]!;
}

export async function createSession(pool: Pool, cfg: Config, accountId: number, ip: string): Promise<string> {
  const token = newToken();
  await pool.query(
    `INSERT INTO ${q(cfg.launcherDb)}.session (token_hash, account_id, expires_at, last_ip)
     VALUES (?, ?, DATE_ADD(NOW(), INTERVAL ? DAY), ?)`,
    [hashToken(token), accountId, cfg.sessionDays, ip.slice(0, 45)],
  );
  return token;
}

/** Returns the account id for a live session and slides its expiry (written back at most once an hour). */
export async function resolveSession(pool: Pool, cfg: Config, token: string, ip: string): Promise<number | null> {
  const hash = hashToken(token);
  const [rows] = await pool.query(
    `SELECT account_id FROM ${q(cfg.launcherDb)}.session WHERE token_hash = ? AND expires_at > NOW()`,
    [hash],
  );
  const row = (rows as Array<{ account_id: number }>)[0];
  if (!row) return null;
  await pool.query(
    `UPDATE ${q(cfg.launcherDb)}.session
        SET expires_at = DATE_ADD(NOW(), INTERVAL ? DAY), last_ip = ?
      WHERE token_hash = ? AND expires_at < DATE_ADD(NOW(), INTERVAL ? HOUR)`,
    [cfg.sessionDays, ip.slice(0, 45), hash, cfg.sessionDays * 24 - 1],
  );
  return Number(row.account_id);
}

export async function revokeSession(pool: Pool, cfg: Config, token: string): Promise<void> {
  await pool.query(`DELETE FROM ${q(cfg.launcherDb)}.session WHERE token_hash = ?`, [hashToken(token)]);
}

export async function revokeAccountSessions(
  pool: Pool,
  cfg: Config,
  accountId: number,
  exceptToken?: string,
): Promise<number> {
  const [res] = exceptToken
    ? await pool.query(`DELETE FROM ${q(cfg.launcherDb)}.session WHERE account_id = ? AND token_hash <> ?`, [
        accountId,
        hashToken(exceptToken),
      ])
    : await pool.query(`DELETE FROM ${q(cfg.launcherDb)}.session WHERE account_id = ?`, [accountId]);
  return (res as { affectedRows: number }).affectedRows;
}

export async function purgeExpiredSessions(pool: Pool, cfg: Config): Promise<number> {
  const [res] = await pool.query(`DELETE FROM ${q(cfg.launcherDb)}.session WHERE expires_at <= NOW()`);
  return (res as { affectedRows: number }).affectedRows;
}
