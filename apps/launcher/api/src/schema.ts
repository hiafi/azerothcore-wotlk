// Own schema (acore_launcher), created and migrated by the API at startup. Deliberately NOT part of AzerothCore's
// data/sql/updates, so the core DB updater never sees it.
import type { Config } from './config.js';
import { q, type Pool } from './db.js';

interface Migration {
  version: number;
  statements: (launcherDb: string) => string[];
}

const MIGRATIONS: Migration[] = [
  {
    version: 1,
    statements: (db) => [
      `CREATE TABLE IF NOT EXISTS ${q(db)}.invite_code (
         code VARCHAR(32) NOT NULL,
         created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
         created_by VARCHAR(64) NOT NULL DEFAULT 'cli',
         used_by_account_id INT UNSIGNED NULL,
         used_at TIMESTAMP NULL,
         note VARCHAR(255) NOT NULL DEFAULT '',
         revoked TINYINT UNSIGNED NOT NULL DEFAULT 0,
         PRIMARY KEY (code),
         KEY idx_used_by (used_by_account_id)
       ) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci`,
      `CREATE TABLE IF NOT EXISTS ${q(db)}.session (
         token_hash BINARY(32) NOT NULL,
         account_id INT UNSIGNED NOT NULL,
         created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
         expires_at TIMESTAMP NOT NULL,
         last_ip VARCHAR(45) NOT NULL DEFAULT '',
         PRIMARY KEY (token_hash),
         KEY idx_account (account_id),
         KEY idx_expires (expires_at)
       ) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci`,
    ],
  },
];

export const LATEST_SCHEMA_VERSION = MIGRATIONS[MIGRATIONS.length - 1]!.version;

export async function bootstrapSchema(pool: Pool, cfg: Config): Promise<number> {
  const db = cfg.launcherDb;
  await pool.query(`CREATE DATABASE IF NOT EXISTS ${q(db)} DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci`);
  await pool.query(
    `CREATE TABLE IF NOT EXISTS ${q(db)}.schema_version (
       version INT UNSIGNED NOT NULL,
       applied_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
     ) ENGINE=InnoDB`,
  );
  const [rows] = await pool.query(`SELECT COALESCE(MAX(version), 0) AS v FROM ${q(db)}.schema_version`);
  let current = Number((rows as Array<{ v: number }>)[0]!.v);
  for (const m of MIGRATIONS) {
    if (m.version <= current) continue;
    for (const sql of m.statements(db)) await pool.query(sql);
    await pool.query(`INSERT INTO ${q(db)}.schema_version (version) VALUES (?)`, [m.version]);
    current = m.version;
  }
  return current;
}
