// SRP6 registration data in AzerothCore's format.
// Derived from src/common/Cryptography/Authentication/SRP6.cpp:
//   v = g ^ SHA1(salt || SHA1(USER ":" PASS)) mod N
// - the 20-byte digest is read as a LITTLE-endian integer (BigNumber(std::array) defaults to littleEndian)
// - N is HexStrToByteArray<32>(hex, reverse=true) read little-endian, i.e. numerically the plain hex literal
// - the verifier is written LITTLE-endian into 32 bytes, zero padded at the END (BN_bn2lebinpad)
// - g = 7, salt = 32 random bytes
import { createHash, randomBytes } from 'node:crypto';

export const SRP6_G = 7n;
export const SRP6_N = BigInt('0x894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7');
export const SALT_LENGTH = 32;
export const VERIFIER_LENGTH = 32;

/** Utf8ToUpperOnlyLatin: only a-z are upper-cased (AccountMgr does this to username, password and email). */
export function upperOnlyLatin(s: string): string {
  return s.replace(/[a-z]/g, (c) => c.toUpperCase());
}

export function sha1(...parts: Buffer[]): Buffer {
  const h = createHash('sha1');
  for (const p of parts) h.update(p);
  return h.digest();
}

export function leToBigInt(buf: Uint8Array): bigint {
  let r = 0n;
  for (let i = buf.length - 1; i >= 0; i--) r = (r << 8n) | BigInt(buf[i]!);
  return r;
}

export function bigIntToLe(n: bigint, size: number): Buffer {
  const out = Buffer.alloc(size);
  let v = n;
  for (let i = 0; i < size; i++) {
    out[i] = Number(v & 0xffn);
    v >>= 8n;
  }
  if (v !== 0n) throw new Error('value does not fit');
  return out;
}

export function modPow(base: bigint, exp: bigint, mod: bigint): bigint {
  let result = 1n;
  let b = base % mod;
  let e = exp;
  while (e > 0n) {
    if (e & 1n) result = (result * b) % mod;
    b = (b * b) % mod;
    e >>= 1n;
  }
  return result;
}

/** Verifier for already-normalised (upper-cased) username and password. */
export function calculateVerifier(username: string, password: string, salt: Buffer): Buffer {
  const inner = sha1(Buffer.from(`${username}:${password}`, 'utf8'));
  const x = leToBigInt(sha1(salt, inner));
  return bigIntToLe(modPow(SRP6_G, x, SRP6_N), VERIFIER_LENGTH);
}

/** Upper-cases like AccountMgr and returns a fresh random salt with its verifier. */
export function makeRegistrationData(username: string, password: string): { salt: Buffer; verifier: Buffer } {
  const salt = randomBytes(SALT_LENGTH);
  return { salt, verifier: calculateVerifier(upperOnlyLatin(username), upperOnlyLatin(password), salt) };
}

export function verifyPassword(username: string, password: string, salt: Buffer, verifier: Buffer): boolean {
  const calc = calculateVerifier(upperOnlyLatin(username), upperOnlyLatin(password), salt);
  // The stored verifier is not secret from the DB's point of view, but compare without early exit anyway.
  let diff = calc.length ^ verifier.length;
  for (let i = 0; i < calc.length; i++) diff |= calc[i]! ^ (verifier[i] ?? 0);
  return diff === 0;
}
