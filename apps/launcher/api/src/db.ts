import mysql, { type Pool, type PoolConnection } from 'mysql2/promise';
import type { Config } from './config.js';

export type { Pool, PoolConnection };

export function createPool(cfg: Config): Pool {
  const pool = mysql.createPool({
    host: cfg.dbHost,
    port: cfg.dbPort,
    user: cfg.dbUser,
    password: cfg.dbPassword,
    allowPublicKeyRetrieval: cfg.dbAllowPublicKeyRetrieval,
    ssl: cfg.dbSsl ? { rejectUnauthorized: false } : undefined,
    waitForConnections: true,
    connectionLimit: 10,
    charset: 'utf8mb4',
    dateStrings: false,
    timezone: 'Z',
  });
  // TIMESTAMP columns are read and written in UTC regardless of the server's zone.
  pool.pool.on('connection', (conn) => {
    conn.query("SET time_zone = '+00:00'");
  });
  return pool;
}

/** Backtick-quote a schema name already validated against /^[A-Za-z0-9_]+$/. */
export function q(schema: string): string {
  return `\`${schema}\``;
}

export async function withTransaction<T>(pool: Pool, fn: (conn: PoolConnection) => Promise<T>): Promise<T> {
  const conn = await pool.getConnection();
  try {
    await conn.beginTransaction();
    const result = await fn(conn);
    await conn.commit();
    return result;
  } catch (err) {
    try {
      await conn.rollback();
    } catch {
      /* connection already broken */
    }
    throw err;
  } finally {
    conn.release();
  }
}

export function isDupEntry(err: unknown): boolean {
  return typeof err === 'object' && err !== null && (err as { code?: string }).code === 'ER_DUP_ENTRY';
}
