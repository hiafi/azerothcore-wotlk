import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { runCli, CliError } from '../src/cli.js';
import type { Config } from '../src/config.js';
import type { Pool } from '../src/db.js';
import { createSession } from '../src/sessions.js';
import { buildServer } from '../src/server.js';
import { rootConn, setup } from './helpers.js';

let cfg: Config;
let pool: Pool;

beforeEach(async () => {
  ({ cfg, pool } = await setup());
});
afterEach(() => pool.end());

async function sqlRows(q: string): Promise<unknown[]> {
  const c = await rootConn();
  try {
    return (await c.query(q))[0] as unknown[];
  } finally {
    await c.end();
  }
}

describe('admin CLI', () => {
  it('invite create mints codes (one per line, grouped) with a note; list shows them', async () => {
    const out = await runCli(['invite', 'create', '--count', '3', '--note', 'for bob'], pool, cfg);
    const codes = out.split('\n');
    expect(codes).toHaveLength(3);
    for (const c of codes) expect(c).toMatch(/^[2-9A-HJKMNP-Z]{4}-[2-9A-HJKMNP-Z]{4}-[2-9A-HJKMNP-Z]{4}$/);
    expect(new Set(codes).size).toBe(3);
    const list = await runCli(['invite', 'list'], pool, cfg);
    expect(list.split('\n')).toHaveLength(3);
    expect(list).toContain('unused');
    expect(list).toContain('# for bob');
  });

  it('defaults to one code and validates --count', async () => {
    expect((await runCli(['invite', 'create'], pool, cfg)).split('\n')).toHaveLength(1);
    await expect(runCli(['invite', 'create', '--count', '0'], pool, cfg)).rejects.toThrow(CliError);
    await expect(runCli(['invite', 'create', '--count', 'x'], pool, cfg)).rejects.toThrow(CliError);
    await expect(runCli(['invite', 'create', '--bogus', '1'], pool, cfg)).rejects.toThrow(/unknown option/);
  });

  it('list shows who used a code; --unused hides used and revoked ones; revoke works once', async () => {
    const app = buildServer({ pool, cfg });
    const [a, b, c] = (await runCli(['invite', 'create', '--count', '3'], pool, cfg)).split('\n') as [string, string, string];
    expect((await app.inject({ method: 'POST', url: '/api/register', payload: { inviteCode: a, username: 'Redeemer', password: 'Secret123' } })).statusCode).toBe(200);
    expect(await runCli(['invite', 'revoke', b.toLowerCase()], pool, cfg)).toBe('revoked');
    await expect(runCli(['invite', 'revoke', a], pool, cfg)).rejects.toThrow(/already used/);
    await expect(runCli(['invite', 'revoke', 'ZZZZ-ZZZZ-ZZZZ'], pool, cfg)).rejects.toThrow(/no such/);

    const all = await runCli(['invite', 'list'], pool, cfg);
    expect(all).toMatch(new RegExp(`${a}.*used by REDEEMER`));
    expect(all).toMatch(new RegExp(`${b}.*revoked`));
    const unused = await runCli(['invite', 'list', '--unused'], pool, cfg);
    expect(unused.split('\n')).toEqual([expect.stringContaining(c)]);

    // a revoked code cannot be redeemed
    const res = await app.inject({ method: 'POST', url: '/api/register', payload: { inviteCode: b, username: 'Late', password: 'Secret123' } });
    expect(res.statusCode).toBe(403);
    await app.close();
  });

  it('session revoke --user logs the account out everywhere', async () => {
    const app = buildServer({ pool, cfg });
    const [code] = (await runCli(['invite', 'create'], pool, cfg)).split('\n') as [string];
    const reg = await app.inject({ method: 'POST', url: '/api/register', payload: { inviteCode: code, username: 'Kicked', password: 'Secret123' } });
    const token = JSON.parse(reg.body).token as string;
    const id = ((await sqlRows("SELECT id FROM acore_auth.account WHERE username='KICKED'")) as Array<{ id: number }>)[0]!.id;
    await createSession(pool, cfg, id, '1.2.3.4');
    expect(await runCli(['session', 'revoke', '--user', 'kicked'], pool, cfg)).toBe('revoked 2 sessions');
    const me = await app.inject({ method: 'GET', url: '/api/me', headers: { authorization: `Bearer ${token}` } });
    expect(me.statusCode).toBe(401);
    await expect(runCli(['session', 'revoke', '--user', 'ghost'], pool, cfg)).rejects.toThrow(/no such account/);
    await expect(runCli(['session', 'revoke'], pool, cfg)).rejects.toThrow(/usage/);
    await app.close();
  });

  it('prints usage for unknown commands', async () => {
    await expect(runCli(['frobnicate'], pool, cfg)).rejects.toThrow(/invite create/);
    await expect(runCli([], pool, cfg)).rejects.toThrow(CliError);
  });
});
