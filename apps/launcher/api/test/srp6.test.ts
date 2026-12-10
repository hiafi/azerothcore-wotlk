import { createHash, randomBytes } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { calculateVerifier, makeRegistrationData, SRP6_N, upperOnlyLatin, verifyPassword } from '../src/srp6.js';

interface Vector {
  username: string;
  password: string;
  salt: string;
  verifier: string;
  note?: string;
}
// Generated with Python hashlib + pow() (see the report), independent of the TypeScript implementation.
const vectors = JSON.parse(readFileSync(new URL('./fixtures/srp6-vectors.json', import.meta.url), 'utf8')) as Vector[];

describe('SRP6 verifier', () => {
  it('has the AzerothCore prime', () => {
    expect(SRP6_N.toString(16).toUpperCase()).toBe('894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7');
  });

  it.each(vectors.map((v) => [v.username + '/' + v.password, v] as const))('matches Python vector %s', (_n, v) => {
    const out = calculateVerifier(v.username, v.password, Buffer.from(v.salt, 'hex'));
    expect(out.toString('hex')).toBe(v.verifier);
    expect(verifyPassword(v.username, v.password, Buffer.from(v.salt, 'hex'), Buffer.from(v.verifier, 'hex'))).toBe(true);
    expect(verifyPassword(v.username, v.password + 'X', Buffer.from(v.salt, 'hex'), Buffer.from(v.verifier, 'hex'))).toBe(false);
  });

  it('includes a vector whose verifier needs zero padding at the END', () => {
    expect(vectors.some((v) => v.verifier.endsWith('00'))).toBe(true);
  });

  // The community PHP/gmp registration code (strrev + little-endian import/export), re-implemented without any
  // helper shared with src/srp6.ts: gmp_import(strrev(bin)) is a big-endian read of the reversed bytes.
  function phpStyle(user: string, pass: string, salt: Buffer): string {
    const rev = (b: Buffer) => Buffer.from(b).reverse();
    const h1 = createHash('sha1').update(`${user.toUpperCase()}:${pass.toUpperCase()}`).digest();
    const h2 = createHash('sha1').update(Buffer.concat([salt, h1])).digest();
    const x = BigInt('0x' + rev(h2).toString('hex'));
    const n = BigInt('0x894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7');
    let r = 1n;
    let base = 7n;
    for (let e = x; e > 0n; e >>= 1n) {
      if (e & 1n) r = (r * base) % n;
      base = (base * base) % n;
    }
    // gmp_export(.., -1) little-endian, then str_pad(.., 32, chr(0), STR_PAD_RIGHT)
    let hex = r.toString(16);
    if (hex.length % 2) hex = '0' + hex;
    return rev(Buffer.from(hex, 'hex')).toString('hex').padEnd(64, '0');
  }

  it('agrees with the PHP/gmp algorithm on 40 random inputs', () => {
    for (let i = 0; i < 40; i++) {
      const user = randomBytes(5).toString('hex').toUpperCase().slice(0, 1 + (i % 9));
      const pass = randomBytes(8).toString('base64').replace(/[^A-Za-z0-9]/g, 'q').slice(0, 1 + (i % 16));
      const salt = randomBytes(32);
      expect(calculateVerifier(user.toUpperCase(), pass.toUpperCase(), salt).toString('hex')).toBe(
        phpStyle(user, pass, salt),
      );
    }
  });

  it('upper-cases only a-z (Utf8ToUpperOnlyLatin)', () => {
    expect(upperOnlyLatin('abcXYZ09é ß')).toBe('ABCXYZ09é ß');
  });

  it('makeRegistrationData upper-cases, uses a fresh 32-byte salt and verifies', () => {
    const a = makeRegistrationData('MixedCase', 'passWord1');
    const b = makeRegistrationData('MixedCase', 'passWord1');
    expect(a.salt).toHaveLength(32);
    expect(a.verifier).toHaveLength(32);
    expect(a.salt.equals(b.salt)).toBe(false);
    expect(verifyPassword('MIXEDCASE', 'PASSWORD1', a.salt, a.verifier)).toBe(true);
    expect(verifyPassword('mixedcase', 'password1', a.salt, a.verifier)).toBe(true); // case-insensitive like the game
    expect(verifyPassword('MIXEDCASE', 'PASSWORD2', a.salt, a.verifier)).toBe(false);
  });
});
