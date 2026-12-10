// CLI: AUTH_PROBE_PASSWORD=... node dist/auth-probe.js --host ac-authserver --port 3724 --user NAME
// WARNING: a successful probe updates the account's session_key/last_ip/last_login in the real authserver.
// Only run it against accounts you created for testing.
import { probeLogin } from './probe.js';

function arg(name: string, def?: string): string | undefined {
  const i = process.argv.indexOf(`--${name}`);
  return i >= 0 ? process.argv[i + 1] : def;
}

async function main(): Promise<void> {
  const host = arg('host', '127.0.0.1')!;
  const port = Number(arg('port', '3724'));
  const user = arg('user');
  const password = process.env.AUTH_PROBE_PASSWORD;
  if (!user || !password) {
    process.stderr.write('usage: AUTH_PROBE_PASSWORD=... auth-probe --host H --port P --user NAME\n');
    process.exitCode = 2;
    return;
  }
  const r = await probeLogin({ host, port, username: user, password });
  process.stdout.write(`${r.ok ? 'OK' : 'FAIL'} [${r.stage}] ${r.message}\n`);
  process.exitCode = r.ok ? 0 : 1;
}

void main();
