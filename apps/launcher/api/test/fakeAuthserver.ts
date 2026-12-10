// A fake authserver: a port of AuthSession::HandleLogonChallenge / LogonChallengeCallback / HandleLogonProof and
// SRP6::VerifyChallengeResponse. It works only from the STORED salt + verifier (as the real one does) and shares no
// code with the API's srp6.ts or the probe client, so "API-registered account is accepted" is an independent check.
import { createHash, randomBytes } from 'node:crypto';
import net from 'node:net';

const sha1 = (...p: Buffer[]): Buffer => {
  const h = createHash('sha1');
  for (const x of p) h.update(x);
  return h.digest();
};
const le = (b: Uint8Array): bigint => BigInt('0x' + (Buffer.from(b).reverse().toString('hex') || '0'));
const toLe = (n: bigint, len: number): Buffer => {
  const hex = n.toString(16).padStart(len * 2, '0');
  return Buffer.from(hex, 'hex').reverse();
};
function pow(b: bigint, e: bigint, m: bigint): bigint {
  let r = 1n;
  b %= m;
  while (e > 0n) {
    if (e & 1n) r = (r * b) % m;
    b = (b * b) % m;
    e >>= 1n;
  }
  return r;
}

// SRP6::N is HexStrToByteArray<32>(hex, reverse=true): the array is the hex bytes reversed, i.e. little-endian.
const N_BYTES = Buffer.from('894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7', 'hex').reverse();
const N = le(N_BYTES);
const G_BYTES = Buffer.from([7]);

export type AccountLookup = (login: string) => Promise<{ login: string; salt: Buffer; verifier: Buffer } | null>;

export interface FakeAuthserver {
  port: number;
  close(): Promise<void>;
  /** Logins whose proof was accepted. */
  accepted: string[];
}

export async function startFakeAuthserver(lookup: AccountLookup): Promise<FakeAuthserver> {
  const accepted: string[] = [];
  const server = net.createServer((sock) => {
    let buf = Buffer.alloc(0);
    let state: 'challenge' | 'proof' | 'closed' = 'challenge';
    let acct: { login: string; salt: Buffer; verifier: Buffer } | null = null;
    let B: Buffer = Buffer.alloc(0);
    let b = 0n;
    const take = (n: number): Buffer | null => {
      if (buf.length < n) return null;
      const out = buf.subarray(0, n);
      buf = buf.subarray(n);
      return out;
    };

    const pump = async (): Promise<void> => {
      for (;;) {
        if (state === 'challenge') {
          if (buf.length < 4) return;
          const size = buf.readUInt16LE(2);
          if (buf.length < 4 + size) return;
          const pkt = take(4 + size)!;
          const iLen = pkt[33]!;
          if (size - 30 !== iLen) return void sock.destroy();
          const login = pkt.subarray(34, 34 + iLen).toString('latin1');
          acct = await lookup(login);
          if (!acct) {
            sock.write(Buffer.from([0, 0, 4]));
            state = 'closed';
            return;
          }
          const v = le(acct.verifier);
          b = le(randomBytes(32));
          B = toLe((pow(7n, b, N) + v * 3n) % N, 32);
          sock.write(Buffer.concat([
            Buffer.from([0, 0, 0]), B, Buffer.from([1]), G_BYTES, Buffer.from([32]), N_BYTES, acct.salt,
            Buffer.alloc(16, 0xba), Buffer.from([0]),
          ]));
          state = 'proof';
        } else if (state === 'proof') {
          const pkt = take(1 + 32 + 20 + 20 + 1 + 1);
          if (!pkt) return;
          const A = pkt.subarray(1, 33);
          const clientM = pkt.subarray(33, 53);
          const v = le(acct!.verifier);
          if (le(A) % N === 0n) return void sock.destroy();
          const u = le(sha1(A, B));
          const S = toLe(pow((le(A) * pow(v, u, N)) % N, b, N), 32);
          // SHA1Interleave
          const b0 = Buffer.alloc(16);
          const b1 = Buffer.alloc(16);
          for (let i = 0; i < 16; i++) {
            b0[i] = S[2 * i]!;
            b1[i] = S[2 * i + 1]!;
          }
          let p = 0;
          while (p < 32 && !S[p]) p++;
          if (p & 1) p++;
          p /= 2;
          const h0 = sha1(b0.subarray(p));
          const h1 = sha1(b1.subarray(p));
          const K = Buffer.alloc(40);
          for (let i = 0; i < 20; i++) {
            K[2 * i] = h0[i]!;
            K[2 * i + 1] = h1[i]!;
          }
          const nh = sha1(N_BYTES);
          const gh = sha1(G_BYTES);
          const ng = Buffer.alloc(20);
          for (let i = 0; i < 20; i++) ng[i] = nh[i]! ^ gh[i]!;
          const ourM = sha1(ng, sha1(Buffer.from(acct!.login, 'latin1')), acct!.salt, A, B, K);
          if (ourM.equals(clientM)) {
            accepted.push(acct!.login);
            const M2 = sha1(A, clientM, K);
            sock.write(Buffer.concat([Buffer.from([1, 0]), M2, Buffer.alloc(4 + 4 + 2)]));
          } else {
            sock.write(Buffer.from([1, 4, 0, 0]));
          }
          state = 'closed';
          return;
        } else return;
      }
    };
    sock.on('data', (d) => {
      buf = Buffer.concat([buf, d]);
      pump().catch(() => sock.destroy());
    });
    sock.on('error', () => undefined);
  });
  await new Promise<void>((r) => server.listen(0, '127.0.0.1', r));
  return {
    port: (server.address() as net.AddressInfo).port,
    accepted,
    close: () => new Promise((r) => server.close(() => r())),
  };
}
