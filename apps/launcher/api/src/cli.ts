import { AccountService } from './accounts.js';
import { loadConfig, type Config } from './config.js';
import { createPool, type Pool } from './db.js';
import { createInvites, formatCode, listInvites, revokeInvite } from './invites.js';
import { bootstrapSchema } from './schema.js';
import { revokeAccountSessions } from './sessions.js';

export const USAGE = `launcher-api admin CLI

  invite create [--count N] [--note TEXT]   mint N invite codes (default 1), one per line
  invite list [--unused]                    list codes (all, or only unused and not revoked)
  invite revoke CODE                        revoke an unused code
  session revoke --user NAME                log NAME out everywhere (patch access ends within ~15 s)

Run inside the container:  docker exec launcher-api node dist/cli.js <command>
`;

export class CliError extends Error {}

function parseFlags(args: string[], known: string[], booleans: string[] = []): { flags: Record<string, string>; rest: string[] } {
  const flags: Record<string, string> = {};
  const rest: string[] = [];
  for (let i = 0; i < args.length; i++) {
    const a = args[i]!;
    if (a.startsWith('--')) {
      const name = a.slice(2);
      if (booleans.includes(name)) {
        flags[name] = 'true';
      } else if (known.includes(name)) {
        const v = args[++i];
        if (v === undefined) throw new CliError(`--${name} needs a value`);
        flags[name] = v;
      } else {
        throw new CliError(`unknown option --${name}`);
      }
    } else {
      rest.push(a);
    }
  }
  return { flags, rest };
}

const fmtDate = (d: Date | null): string => (d ? new Date(d).toISOString().replace('T', ' ').slice(0, 19) : '-');

/** Runs one CLI command and returns the text to print. Throws CliError for usage problems. */
export async function runCli(args: string[], pool: Pool, cfg: Config): Promise<string> {
  const [group, action, ...tail] = args;
  if (group === 'invite' && action === 'create') {
    const { flags } = parseFlags(tail, ['count', 'note']);
    const count = flags.count === undefined ? 1 : Number(flags.count);
    if (!Number.isInteger(count) || count < 1 || count > 500) throw new CliError('--count must be 1..500');
    const codes = await createInvites(pool, cfg, count, flags.note ?? '');
    return codes.map(formatCode).join('\n');
  }
  if (group === 'invite' && action === 'list') {
    const { flags } = parseFlags(tail, [], ['unused']);
    const rows = await listInvites(pool, cfg, { unusedOnly: flags.unused === 'true' });
    if (rows.length === 0) return '(no invite codes)';
    return rows
      .map((r) => {
        const state = r.usedByAccountId !== null ? `used by ${r.usedByUsername ?? `#${r.usedByAccountId}`} ${fmtDate(r.usedAt)}`
          : r.revoked ? 'revoked' : 'unused';
        return `${formatCode(r.code)}  ${fmtDate(r.createdAt)}  ${state}${r.note ? `  # ${r.note}` : ''}`;
      })
      .join('\n');
  }
  if (group === 'invite' && action === 'revoke') {
    const { rest } = parseFlags(tail, []);
    if (rest.length !== 1) throw new CliError('usage: invite revoke CODE');
    const res = await revokeInvite(pool, cfg, rest[0]!);
    if (res === 'not_found') throw new CliError('no such invite code');
    if (res === 'used') throw new CliError('that code was already used');
    return 'revoked';
  }
  if (group === 'session' && action === 'revoke') {
    const { flags } = parseFlags(tail, ['user']);
    if (!flags.user) throw new CliError('usage: session revoke --user NAME');
    const id = await new AccountService(pool, cfg).idByUsername(flags.user);
    if (id === null) throw new CliError(`no such account: ${flags.user}`);
    const n = await revokeAccountSessions(pool, cfg, id);
    return `revoked ${n} session${n === 1 ? '' : 's'}`;
  }
  throw new CliError(USAGE);
}

async function main(): Promise<void> {
  const args = process.argv.slice(2);
  if (args.length === 0 || args[0] === '--help' || args[0] === '-h') {
    process.stdout.write(USAGE);
    return;
  }
  const cfg = loadConfig();
  const pool = createPool(cfg);
  try {
    await bootstrapSchema(pool, cfg);
    process.stdout.write(`${await runCli(args, pool, cfg)}\n`);
  } catch (err) {
    process.stderr.write(`${err instanceof CliError ? err.message.trimEnd() : `error: ${(err as Error).message}`}\n`);
    process.exitCode = err instanceof CliError && err.message === USAGE ? 2 : 1;
  } finally {
    await pool.end();
  }
}

// Only run when executed directly (tests import runCli).
if (process.argv[1] && /cli\.(js|ts)$/.test(process.argv[1])) void main();
