// Minimal WoW 3.3.5 authserver client: proves that an account (as written by this API or by the worldserver) can log
// in against the REAL authserver, i.e. that salt/verifier byte order is right. Mirrors AuthSession.cpp:
// challenge (cmd 0), proof (cmd 1), verifies the server's M2. Not a game client: it never asks for the realm list.
import { randomBytes } from 'node:crypto';
import net from 'node:net';
import { bigIntToLe, leToBigInt, modPow, sha1, upperOnlyLatin } from './srp6.js';

export type ProbeStage = 'connect' | 'challenge' | 'proof' | 'done';

export interface ProbeResult {
  ok: boolean;
  stage: ProbeStage;
  message: string;
  /** Raw authserver error byte, when it sent one (4 = unknown account/wrong password, 3 = banned, 9 = bad version). */
  errorCode?: number;
}

export interface ProbeOptions {
  host: string;
  port: number;
  username: string;
  password: string;
  build?: number;
  timeoutMs?: number;
}

class Reader {
  private buf = Buffer.alloc(0);
  private waiter: (() => void) | null = null;
  private failure: Error | null = null;

  constructor(private readonly sock: net.Socket) {
    sock.on('data', (d) => {
      this.buf = Buffer.concat([this.buf, d]);
      this.wake();
    });
    sock.on('error', (e) => {
      this.failure = e;
      this.wake();
    });
    sock.on('close', () => {
      this.failure ??= new Error('connection closed by the authserver');
      this.wake();
    });
  }

  private wake(): void {
    const w = this.waiter;
    this.waiter = null;
    w?.();
  }

  async read(n: number): Promise<Buffer> {
    while (this.buf.length < n) {
      if (this.failure) throw this.failure;
      await new Promise<void>((r) => (this.waiter = r));
    }
    const out = this.buf.subarray(0, n);
    this.buf = this.buf.subarray(n);
    return out;
  }
}

const g = (n: number): Buffer => Buffer.from([n]);

function interleave(S: Buffer): Buffer {
  const b0 = Buffer.alloc(16);
  const b1 = Buffer.alloc(16);
  for (let i = 0; i < 16; i++) {
    b0[i] = S[2 * i]!;
    b1[i] = S[2 * i + 1]!;
  }
  let p = 0;
  while (p < 32 && S[p] === 0) p++;
  if (p & 1) p++;
  p = Math.floor(p / 2);
  const h0 = sha1(b0.subarray(p));
  const h1 = sha1(b1.subarray(p));
  const K = Buffer.alloc(40);
  for (let i = 0; i < 20; i++) {
    K[2 * i] = h0[i]!;
    K[2 * i + 1] = h1[i]!;
  }
  return K;
}

export async function probeLogin(opts: ProbeOptions): Promise<ProbeResult> {
  const user = upperOnlyLatin(opts.username);
  const pass = upperOnlyLatin(opts.password);
  const sock = net.connect({ host: opts.host, port: opts.port });
  let stage: ProbeStage = 'connect';
  const timer = setTimeout(() => sock.destroy(new Error('timed out')), opts.timeoutMs ?? 10_000);
  try {
    await new Promise<void>((res, rej) => {
      sock.once('connect', res);
      sock.once('error', rej);
    });
    const rd = new Reader(sock);
    stage = 'challenge';

    // AUTH_LOGON_CHALLENGE_C: cmd, error, size(u16), "\0WoW" reversed, 3.3.5 build, "x86", "Win", "enUS" (all reversed)
    const I = Buffer.from(user, 'latin1');
    const hdr = Buffer.alloc(34);
    hdr[0] = 0;
    hdr[1] = 3;
    hdr.writeUInt16LE(30 + I.length, 2);
    hdr.write('WoW\0', 4, 'latin1');
    hdr[8] = 3;
    hdr[9] = 3;
    hdr[10] = 5;
    hdr.writeUInt16LE(opts.build ?? 12340, 11);
    hdr.write('68x\0', 13, 'latin1'); // "x86\0" reversed
    hdr.write('niW\0', 17, 'latin1'); // "Win" reversed, NUL padded
    hdr.write('SUne', 21, 'latin1'); // "enUS" reversed
    hdr.writeUInt32LE(60, 25);
    hdr.writeUInt32LE(0, 29);
    hdr[33] = I.length;
    sock.write(Buffer.concat([hdr, I]));

    const h = await rd.read(3);
    if (h[0] !== 0) return { ok: false, stage, message: `unexpected challenge reply command ${h[0]}` };
    if (h[2] !== 0) {
      return { ok: false, stage, errorCode: h[2], message: `authserver refused the challenge (error ${h[2]}; 4 = unknown account)` };
    }
    const B = await rd.read(32);
    const gLen = (await rd.read(1))[0]!;
    const gBytes = await rd.read(gLen);
    const nLen = (await rd.read(1))[0]!;
    const NBytes = await rd.read(nLen);
    const salt = await rd.read(32);
    await rd.read(16); // version challenge
    const secFlags = (await rd.read(1))[0]!;
    if (secFlags !== 0) return { ok: false, stage, message: `account requires extra security (flags ${secFlags})` };

    stage = 'proof';
    const N = leToBigInt(NBytes);
    const gInt = leToBigInt(gBytes);
    const a = leToBigInt(randomBytes(19));
    const A = bigIntToLe(modPow(gInt, a, N), 32);
    const x = leToBigInt(sha1(salt, sha1(Buffer.from(`${user}:${pass}`, 'utf8'))));
    const u = leToBigInt(sha1(A, B));
    const gx = modPow(gInt, x, N);
    const base = (((leToBigInt(B) - 3n * gx) % N) + N) % N;
    const S = bigIntToLe(modPow(base, a + u * x, N), 32);
    const K = interleave(S);
    const NgHash = sha1(NBytes);
    const gHash = sha1(gBytes);
    const ng = Buffer.alloc(20);
    for (let i = 0; i < 20; i++) ng[i] = NgHash[i]! ^ gHash[i]!;
    const M1 = sha1(ng, sha1(Buffer.from(user, 'latin1')), salt, A, B, K);

    // AUTH_LOGON_PROOF_C: cmd, A, M1, crc_hash(20 zero: authserver StrictVersionCheck must be off), keys, flags
    sock.write(Buffer.concat([g(1), A, M1, Buffer.alloc(20), g(0), g(0)]));

    const p = await rd.read(2);
    if (p[0] !== 1) return { ok: false, stage, message: `unexpected proof reply command ${p[0]}` };
    if (p[1] !== 0) {
      return {
        ok: false,
        stage,
        errorCode: p[1],
        message: `authserver rejected the proof (error ${p[1]}; 4 = wrong password or bad verifier)`,
      };
    }
    const M2 = await rd.read(20);
    if (!M2.equals(sha1(A, M1, K))) return { ok: false, stage, message: 'server proof (M2) did not verify' };
    stage = 'done';
    return { ok: true, stage, message: 'login accepted; server proof verified' };
  } catch (err) {
    return { ok: false, stage, message: (err as Error).message };
  } finally {
    clearTimeout(timer);
    sock.destroy();
  }
}
