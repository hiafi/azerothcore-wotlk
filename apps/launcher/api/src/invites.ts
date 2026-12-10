import { randomInt } from 'node:crypto';
import type { Config } from './config.js';
import { q, type Pool } from './db.js';

// Crockford-style alphabet without 0/O/1/I/L so codes survive being read out.
const ALPHABET = '23456789ABCDEFGHJKMNPQRSTUVWXYZ';
export const CODE_LENGTH = 12;

export function generateCode(): string {
  let s = '';
  for (let i = 0; i < CODE_LENGTH; i++) s += ALPHABET[randomInt(ALPHABET.length)];
  return s;
}

/** Storage and comparison form: upper-case alphanumerics only ("abcd-efgh" -> "ABCDEFGH"). */
export function normalizeCode(raw: string): string {
  return raw.toUpperCase().replace(/[^A-Z0-9]/g, '');
}

export function formatCode(code: string): string {
  return code.replace(/(.{4})(?=.)/g, '$1-');
}

export interface InviteRow {
  code: string;
  createdAt: Date;
  createdBy: string;
  usedByAccountId: number | null;
  usedByUsername: string | null;
  usedAt: Date | null;
  note: string;
  revoked: boolean;
}

export async function createInvites(
  pool: Pool,
  cfg: Config,
  count: number,
  note: string,
  createdBy = 'cli',
): Promise<string[]> {
  const out: string[] = [];
  while (out.length < count) {
    const code = generateCode();
    try {
      await pool.query(`INSERT INTO ${q(cfg.launcherDb)}.invite_code (code, created_by, note) VALUES (?, ?, ?)`, [
        code,
        createdBy,
        note,
      ]);
      out.push(code);
    } catch (err) {
      if ((err as { code?: string }).code !== 'ER_DUP_ENTRY') throw err; // astronomically unlikely: draw again
    }
  }
  return out;
}

export async function listInvites(pool: Pool, cfg: Config, opts: { unusedOnly?: boolean } = {}): Promise<InviteRow[]> {
  const [rows] = await pool.query(
    `SELECT i.code, i.created_at, i.created_by, i.used_by_account_id, a.username AS used_by_username, i.used_at,
            i.note, i.revoked
       FROM ${q(cfg.launcherDb)}.invite_code i
       LEFT JOIN ${q(cfg.authDb)}.account a ON a.id = i.used_by_account_id
      ${opts.unusedOnly ? 'WHERE i.used_by_account_id IS NULL AND i.revoked = 0' : ''}
      ORDER BY i.created_at, i.code`,
  );
  return (rows as Array<Record<string, unknown>>).map((r) => ({
    code: String(r.code),
    createdAt: r.created_at as Date,
    createdBy: String(r.created_by),
    usedByAccountId: r.used_by_account_id === null ? null : Number(r.used_by_account_id),
    usedByUsername: r.used_by_username === null ? null : String(r.used_by_username),
    usedAt: (r.used_at as Date | null) ?? null,
    note: String(r.note),
    revoked: Number(r.revoked) === 1,
  }));
}

/** Revokes an unused code. Returns 'revoked', 'used' (already redeemed) or 'not_found'. */
export async function revokeInvite(pool: Pool, cfg: Config, rawCode: string): Promise<'revoked' | 'used' | 'not_found'> {
  const code = normalizeCode(rawCode);
  const [res] = await pool.query(
    `UPDATE ${q(cfg.launcherDb)}.invite_code SET revoked = 1 WHERE code = ? AND used_by_account_id IS NULL`,
    [code],
  );
  if ((res as { affectedRows: number }).affectedRows > 0) return 'revoked';
  const [rows] = await pool.query(`SELECT used_by_account_id FROM ${q(cfg.launcherDb)}.invite_code WHERE code = ?`, [
    code,
  ]);
  return (rows as unknown[]).length > 0 ? 'used' : 'not_found';
}
