import type { RowDataPacket } from 'mysql2/promise';
import type { Config } from './config.js';
import { isDupEntry, q, withTransaction, type Pool, type PoolConnection } from './db.js';
import { errors } from './errors.js';
import { normalizeCode } from './invites.js';
import { calculateVerifier, makeRegistrationData, upperOnlyLatin, verifyPassword } from './srp6.js';

export interface BanInfo {
  reason: string;
  unbanDate: string | null; // null = permanent
}

export interface AccountView {
  username: string;
  joindate: string;
  last_login: string | null;
  banned?: BanInfo;
}

interface AccountRow extends RowDataPacket {
  id: number;
  username: string;
  salt: Buffer;
  verifier: Buffer;
  joindate: Date;
  last_login: Date | null;
}

const iso = (d: Date | null | undefined): string | null => (d ? new Date(d).toISOString() : null);

// A throwaway salt/verifier so that an unknown username costs the same as a wrong password.
const DUMMY_SALT = Buffer.alloc(32, 0x5a);
const DUMMY_VERIFIER = calculateVerifier('NOBODY', 'NOPASSWORD', DUMMY_SALT);

export class AccountService {
  constructor(
    private readonly pool: Pool,
    private readonly cfg: Config,
  ) {}

  private get auth(): string {
    return q(this.cfg.authDb);
  }

  private get launcher(): string {
    return q(this.cfg.launcherDb);
  }

  /** Active ban (permanent, or temporary and not yet expired) for the account, if any. */
  async getBan(accountId: number): Promise<BanInfo | null> {
    const [rows] = await this.pool.query<RowDataPacket[]>(
      `SELECT banreason, bandate, unbandate FROM ${this.auth}.account_banned
        WHERE id = ? AND active = 1 AND (unbandate = bandate OR unbandate > UNIX_TIMESTAMP())
        ORDER BY unbandate = bandate DESC, unbandate DESC LIMIT 1`,
      [accountId],
    );
    const r = rows[0];
    if (!r) return null;
    const permanent = Number(r.unbandate) === Number(r.bandate);
    return {
      reason: String(r.banreason ?? ''),
      unbanDate: permanent ? null : new Date(Number(r.unbandate) * 1000).toISOString(),
    };
  }

  private async findByUsername(username: string): Promise<AccountRow | null> {
    const [rows] = await this.pool.query<AccountRow[]>(
      `SELECT id, username, salt, verifier, joindate, last_login FROM ${this.auth}.account WHERE username = ?`,
      [username],
    );
    return rows[0] ?? null;
  }

  private async findById(id: number): Promise<AccountRow | null> {
    const [rows] = await this.pool.query<AccountRow[]>(
      `SELECT id, username, salt, verifier, joindate, last_login FROM ${this.auth}.account WHERE id = ?`,
      [id],
    );
    return rows[0] ?? null;
  }

  private view(row: AccountRow, ban: BanInfo | null): AccountView {
    const v: AccountView = {
      username: upperOnlyLatin(row.username),
      joindate: iso(row.joindate)!,
      last_login: iso(row.last_login),
    };
    if (ban) v.banned = ban;
    return v;
  }

  /** GET /api/me and the `account` of login/register. Null if the account no longer exists. */
  async getView(accountId: number): Promise<AccountView | null> {
    const row = await this.findById(accountId);
    if (!row || this.isBotAccount(row.username)) return null;
    return this.view(row, await this.getBan(accountId));
  }

  /**
   * True for the playerbot accounts (mod-playerbots gives them password = username unless RandomBotRandomPassword is
   * on), which must never get a launcher session. Names are stored upper-cased.
   */
  isBotAccount(username: string): boolean {
    const prefix = upperOnlyLatin(this.cfg.botAccountPrefix);
    return prefix !== '' && upperOnlyLatin(username).startsWith(prefix);
  }

  /**
   * True if the account exists, is not a bot account and is not banned (used by /api/auth/check). `account.locked`
   * is AzerothCore's IP lock, enforced by the authserver at game login, so the launcher ignores it.
   */
  async isUsable(accountId: number): Promise<boolean> {
    const row = await this.findById(accountId);
    if (!row || this.isBotAccount(row.username)) return false;
    return (await this.getBan(accountId)) === null;
  }

  /**
   * Mirrors AccountMgr::CreateAccount (LOGIN_INS_ACCOUNT + LOGIN_INS_REALM_CHARACTERS_INIT) and consumes the invite in
   * the same transaction. `username` and `email` must already be validated/normalised.
   */
  async register(rawInvite: string, username: string, password: string, email: string): Promise<AccountView & { id: number }> {
    const code = normalizeCode(rawInvite);
    if (code.length < 4 || code.length > 32) throw errors.invalidInvite();
    const { salt, verifier } = makeRegistrationData(username, password);

    const id = await withTransaction(this.pool, async (conn: PoolConnection) => {
      const [inv] = await conn.query<RowDataPacket[]>(
        `SELECT used_by_account_id, revoked FROM ${this.launcher}.invite_code WHERE code = ? FOR UPDATE`,
        [code],
      );
      const invite = inv[0];
      if (!invite || invite.used_by_account_id !== null || Number(invite.revoked) === 1) throw errors.invalidInvite();

      const [existing] = await conn.query<RowDataPacket[]>(`SELECT id FROM ${this.auth}.account WHERE username = ?`, [
        username,
      ]);
      if (existing.length > 0) throw errors.usernameTaken();

      let accountId: number;
      try {
        const [res] = await conn.query(
          `INSERT INTO ${this.auth}.account (username, salt, verifier, expansion, reg_mail, email, joindate)
           VALUES (?, ?, ?, ?, ?, ?, NOW())`,
          [username, salt, verifier, this.cfg.expansion, email, email],
        );
        accountId = Number((res as { insertId: number }).insertId);
      } catch (err) {
        if (isDupEntry(err)) throw errors.usernameTaken();
        throw err;
      }
      await conn.query(
        `INSERT INTO ${this.auth}.realmcharacters (realmid, acctid, numchars)
         SELECT id, ?, 0 FROM ${this.auth}.realmlist`,
        [accountId],
      );
      await conn.query(
        `UPDATE ${this.launcher}.invite_code SET used_by_account_id = ?, used_at = NOW() WHERE code = ?`,
        [accountId, code],
      );
      return accountId;
    });

    const view = await this.getView(id);
    return { ...view!, id };
  }

  /**
   * Checks the password. Always does the SRP6 work, even for unknown names, so timing does not reveal them.
   * Returns the account row only when the password is right.
   */
  async checkPassword(
    username: string,
    password: string,
  ): Promise<{ id: number; username: string } | null> {
    const row = await this.findByUsername(username);
    const salt = row?.salt ?? DUMMY_SALT;
    const verifier = row?.verifier ?? DUMMY_VERIFIER;
    const ok = verifyPassword(row?.username ?? username, password, salt, verifier);
    if (!row || !ok) return null;
    return { id: row.id, username: row.username };
  }

  /** Mirrors AccountMgr::ChangePassword (LOGIN_UPD_LOGON): fresh salt, verifier from the STORED username. */
  async changePassword(accountId: number, currentPassword: string, newPassword: string): Promise<void> {
    await withTransaction(this.pool, async (conn) => {
      const [rows] = await conn.query<AccountRow[]>(
        `SELECT id, username, salt, verifier FROM ${this.auth}.account WHERE id = ? FOR UPDATE`,
        [accountId],
      );
      const row = rows[0];
      if (!row) throw errors.unauthorized();
      if (!verifyPassword(row.username, currentPassword, row.salt, row.verifier)) throw errors.wrongPassword();
      const { salt, verifier } = makeRegistrationData(row.username, newPassword);
      await conn.query(`UPDATE ${this.auth}.account SET salt = ?, verifier = ? WHERE id = ?`, [salt, verifier, accountId]);
    });
  }

  async idByUsername(username: string): Promise<number | null> {
    return (await this.findByUsername(upperOnlyLatin(username)))?.id ?? null;
  }
}
