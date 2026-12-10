import { loadConfig } from './config.js';
import { createPool } from './db.js';
import { bootstrapSchema } from './schema.js';
import { buildServer } from './server.js';
import { purgeExpiredSessions } from './sessions.js';

async function main(): Promise<void> {
  const cfg = loadConfig();
  if (!cfg.dbPassword) throw new Error('DB_PASSWORD is not set');
  const pool = createPool(cfg);
  const version = await bootstrapSchema(pool, cfg);
  const app = buildServer({ pool, cfg });
  if (cfg.trustedProxies.length === 0) {
    app.log.warn('TRUSTED_PROXIES is empty: every client behind the reverse proxy shares its IP and one rate-limit bucket');
  }

  const purge = setInterval(() => {
    purgeExpiredSessions(pool, cfg).catch((err) => app.log.warn({ err }, 'session purge failed'));
  }, 6 * 3600_000);
  purge.unref();

  const shutdown = async (signal: string): Promise<void> => {
    app.log.info({ signal }, 'shutting down');
    clearInterval(purge);
    await app.close();
    await pool.end();
    process.exit(0);
  };
  process.on('SIGTERM', () => void shutdown('SIGTERM'));
  process.on('SIGINT', () => void shutdown('SIGINT'));

  await app.listen({ port: cfg.port, host: cfg.host });
  app.log.info({ schemaVersion: version }, 'launcher-api ready');
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
