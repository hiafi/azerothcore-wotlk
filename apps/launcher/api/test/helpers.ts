import mysql, { type Connection } from 'mysql2/promise';
import { inject } from 'vitest';
import { loadConfig, type Config } from '../src/config.js';
import { createPool, type Pool } from '../src/db.js';
import { bootstrapSchema } from '../src/schema.js';

export function testConfig(over: Record<string, string | undefined> = {}): Config {
  return loadConfig({
    DB_HOST: '127.0.0.1',
    DB_PORT: String(inject('dbPort')),
    DB_USER: 'launcher',
    DB_ALLOW_PUBLIC_KEY_RETRIEVAL: 'true', // throwaway loopback container
    DB_PASSWORD: inject('launcherPassword'),
    CHAR_DB: 'acore_characters,acore_characters_b',
    NEWS_FILE: '/nonexistent/news.json',
    LOG_LEVEL: 'silent',
    PROBE_TIMEOUT_MS: '300',
    ...over,
  });
}

export async function rootConn(): Promise<Connection> {
  return mysql.createConnection({
    host: '127.0.0.1',
    port: inject('dbPort'),
    user: 'root',
    password: inject('rootPassword'),
    allowPublicKeyRetrieval: true,
    multipleStatements: true,
  });
}

/** Fresh tables between tests (root, bypasses grants). */
export async function resetDb(): Promise<void> {
  const c = await rootConn();
  await c.query(`
    SET FOREIGN_KEY_CHECKS = 0;
    DELETE FROM acore_auth.account;
    DELETE FROM acore_auth.account_banned;
    DELETE FROM acore_auth.realmcharacters;
    DELETE FROM acore_auth.realmlist;
    DELETE FROM acore_characters.characters;
    DELETE FROM acore_characters_b.characters;
    INSERT INTO acore_auth.realmlist (id, name, address, port, population) VALUES
      (1, 'Classic', '127.0.0.1', 8085, 0.5), (2, 'Freepick', '127.0.0.1', 8086, 0);
  `);
  await c.query('DROP DATABASE IF EXISTS acore_launcher');
  await c.end();
}

export async function setup(over: Record<string, string | undefined> = {}): Promise<{ cfg: Config; pool: Pool }> {
  await resetDb();
  const cfg = testConfig(over);
  const pool = createPool(cfg);
  await bootstrapSchema(pool, cfg);
  return { cfg, pool };
}
