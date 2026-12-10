import { errors } from './errors.js';
import { upperOnlyLatin } from './srp6.js';

export const MAX_ACCOUNT_STR = 17; // AccountMgr / SharedDefines
export const MAX_PASS_STR = 16;
export const MAX_EMAIL_STR = 64;
export const MIN_PASS_LEN = 6;
export const RESERVED_PREFIXES = ['RNDBOT']; // mod-playerbots' account prefix

const USERNAME_RE = /^[A-Z0-9]+$/;

/** Returns the normalised (upper-cased) username or throws invalid_request / reserved_username. */
export function normalizeUsername(raw: unknown): string {
  if (typeof raw !== 'string') throw errors.invalidRequest('username is required');
  const u = upperOnlyLatin(raw.trim());
  if (u.length < 2) throw errors.invalidRequest('Username must be at least 2 characters');
  if (u.length > MAX_ACCOUNT_STR) throw errors.invalidRequest(`Username must be at most ${MAX_ACCOUNT_STR} characters`);
  if (!USERNAME_RE.test(u)) throw errors.invalidRequest('Username may only contain letters and digits');
  if (RESERVED_PREFIXES.some((p) => u.startsWith(p))) throw errors.reservedUsername();
  return u;
}

/** Login does not apply the registration rules (an old account may break them); only sanity limits. */
export function normalizeLoginUsername(raw: unknown): string {
  if (typeof raw !== 'string' || raw.length === 0 || raw.length > 64) throw errors.invalidCredentials();
  return upperOnlyLatin(raw.trim());
}

/** Password as typed; the SRP6 layer upper-cases it. Counted in characters like utf8length. */
export function checkNewPassword(raw: unknown): string {
  if (typeof raw !== 'string') throw errors.invalidRequest('password is required');
  const len = [...raw].length;
  if (len < MIN_PASS_LEN) throw errors.invalidRequest(`Password must be at least ${MIN_PASS_LEN} characters`);
  if (len > MAX_PASS_STR) throw errors.invalidRequest(`Password must be at most ${MAX_PASS_STR} characters`);
  // AC upper-cases only a-z and the client's handling of accented letters may differ: new passwords are printable ASCII.
  if (!/^[\x20-\x7e]+$/.test(raw)) throw errors.invalidRequest('Password may only use plain letters, digits and symbols');
  return raw;
}

export function checkLoginPassword(raw: unknown): string {
  if (typeof raw !== 'string' || raw.length === 0) throw errors.invalidCredentials();
  // Anything longer than the game allows can never match; reject cheaply without leaking which rule.
  if ([...raw].length > MAX_PASS_STR) throw errors.invalidCredentials();
  return raw;
}

export function normalizeEmail(raw: unknown): string {
  if (raw === undefined || raw === null || raw === '') return '';
  if (typeof raw !== 'string') throw errors.invalidRequest('email must be a string');
  const e = raw.trim();
  if (e.length > MAX_EMAIL_STR) throw errors.invalidRequest('Email is too long');
  if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(e)) throw errors.invalidRequest('Email address is not valid');
  return upperOnlyLatin(e);
}
