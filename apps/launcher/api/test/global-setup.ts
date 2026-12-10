// Starts one throwaway mysql:8.4 container for the whole run, loads the auth fixture and the real
// sql/grants.sql (so the tests run as the least-privilege `launcher` user), and removes the container afterwards.
import { execFile } from 'node:child_process';
import { randomBytes } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { promisify } from 'node:util';
import mysql from 'mysql2/promise';
import type { TestProject } from 'vitest/node';

const run = promisify(execFile);
const NAME = `launcher-test-db-${process.pid}`;

declare module 'vitest' {
  export interface ProvidedContext {
    dbPort: number;
    rootPassword: string;
    launcherPassword: string;
  }
}

async function sleep(ms: number): Promise<void> {
  await new Promise((r) => setTimeout(r, ms));
}

export default async function setup(project: TestProject): Promise<() => Promise<void>> {
  const rootPassword = randomBytes(9).toString('hex');
  const launcherPassword = randomBytes(9).toString('hex');
  const teardown = async (): Promise<void> => {
    await run('docker', ['rm', '-f', '-v', NAME]).catch(() => undefined);
  };

  try {
    await run('docker', [
      'run', '-d', '--name', NAME, '--memory', '768m', '--label', 'launcher-api-test=1',
      '-e', `MYSQL_ROOT_PASSWORD=${rootPassword}`,
      '-p', '127.0.0.1::3306',
      'mysql:8.4',
      '--performance-schema=OFF', '--innodb-buffer-pool-size=64M', '--skip-log-bin', '--character-set-server=utf8mb4',
    ]);
    const { stdout } = await run('docker', ['port', NAME, '3306/tcp']);
    const port = Number(/:(\d+)\s*$/m.exec(stdout.trim())![1]);

    // The image starts a temporary server first, then restarts: wait for the real one to answer repeatedly.
    let ok = 0;
    const deadline = Date.now() + 100_000;
    while (ok < 3) {
      if (Date.now() > deadline) throw new Error('mysql test container did not come up');
      try {
        const c = await mysql.createConnection({ host: '127.0.0.1', port, user: 'root', password: rootPassword, allowPublicKeyRetrieval: true });
        await c.query('SELECT 1');
        await c.end();
        ok++;
      } catch {
        ok = 0;
      }
      await sleep(1000);
    }

    const root = await mysql.createConnection({
      host: '127.0.0.1', port, user: 'root', password: rootPassword, multipleStatements: true, allowPublicKeyRetrieval: true,
    });
    await root.query(readFileSync(new URL('./fixtures/schema.sql', import.meta.url), 'utf8'));
    await root.query(
      readFileSync(new URL('../sql/grants.sql', import.meta.url), 'utf8')
        .replaceAll('CHANGE_ME', launcherPassword)
        .replaceAll('CHANGE_HOST', '%')
        // the test DB also has a second realm's characters database
        .replace('-- GRANT SELECT (account, online) ON `acore_characters_freepick`',
                 'GRANT SELECT (account, online) ON `acore_characters_b`'),
    );
    await root.end();

    project.provide('dbPort', port);
    project.provide('rootPassword', rootPassword);
    project.provide('launcherPassword', launcherPassword);
  } catch (err) {
    await teardown();
    throw err;
  }
  return teardown;
}
