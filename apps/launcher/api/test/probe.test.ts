import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { probeLogin } from '../src/probe.js';
import { makeRegistrationData } from '../src/srp6.js';
import { startFakeAuthserver, type FakeAuthserver } from './fakeAuthserver.js';

let server: FakeAuthserver;
const accounts = new Map<string, { login: string; salt: Buffer; verifier: Buffer }>();

beforeAll(async () => {
  for (const [user, pass] of [['PROBEUSER', 'Secret1'], ['A', 'x'], ['LONGNAME12345678', 'PASSWORD1234567']] as const) {
    const { salt, verifier } = makeRegistrationData(user, pass);
    accounts.set(user, { login: user, salt, verifier });
  }
  server = await startFakeAuthserver(async (l) => accounts.get(l) ?? null);
});
afterAll(() => server.close());

const opts = (username: string, password: string) => ({ host: '127.0.0.1', port: server.port, username, password });

describe('auth-probe client vs fake authserver', () => {
  it('accepts the right password (any case) and verifies the server proof', async () => {
    for (const [u, p] of [['PROBEUSER', 'Secret1'], ['probeuser', 'SECRET1'], ['A', 'x'], ['LONGNAME12345678', 'PASSWORD1234567']] as const) {
      const r = await probeLogin(opts(u, p));
      expect(r, `${u}: ${r.message}`).toMatchObject({ ok: true, stage: 'done' });
    }
    expect(server.accepted).toContain('PROBEUSER');
  });

  it('rejects a wrong password at the proof stage', async () => {
    const r = await probeLogin(opts('PROBEUSER', 'nope'));
    expect(r).toMatchObject({ ok: false, stage: 'proof', errorCode: 4 });
  });

  it('reports an unknown account at the challenge stage', async () => {
    const r = await probeLogin(opts('GHOST', 'x'));
    expect(r).toMatchObject({ ok: false, stage: 'challenge', errorCode: 4 });
  });

  it('reports a refused connection', async () => {
    const r = await probeLogin({ host: '127.0.0.1', port: 1, username: 'A', password: 'x', timeoutMs: 2000 });
    expect(r).toMatchObject({ ok: false, stage: 'connect' });
  });
});
