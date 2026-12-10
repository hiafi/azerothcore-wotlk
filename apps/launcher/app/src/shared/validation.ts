// Client-side input rules. They mirror the API's rules (AzerothCore limits: username 17, password 16) only to give
// quick feedback; the server is the authority.

export const MAX_USERNAME = 17;
export const MIN_USERNAME = 2;
export const MAX_PASSWORD = 16;
export const MIN_PASSWORD = 6;
export const MAX_INVITE = 64;
export const MAX_EMAIL = 64;

const USERNAME_RE = /^[A-Za-z0-9]+$/;
// Spaces are allowed inside the code (`ABCD EFGH IJKL`): the API ignores case and separators.
const INVITE_RE = /^[A-Za-z0-9 _-]+$/;
const NEW_PASSWORD_RE = /^[\x20-\x7e]+$/;
const EMAIL_RE = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;

export function usernameError(raw: string): string | null {
  const u = raw.trim();
  if (u.length < MIN_USERNAME) return `Username must be at least ${MIN_USERNAME} characters.`;
  if (u.length > MAX_USERNAME) return `Username must be at most ${MAX_USERNAME} characters.`;
  if (!USERNAME_RE.test(u)) return 'Username may only contain letters and digits.';
  return null;
}

export function newPasswordError(raw: string): string | null {
  const len = [...raw].length;
  if (len < MIN_PASSWORD) return `Password must be at least ${MIN_PASSWORD} characters.`;
  if (len > MAX_PASSWORD) return `Password must be at most ${MAX_PASSWORD} characters.`;
  // The game upper-cases only a-z, and the client's own handling of accented letters may differ.
  if (!NEW_PASSWORD_RE.test(raw)) return 'Password may only use plain letters, digits and symbols (no accents).';
  return null;
}

/** Login accepts anything the game could have: only emptiness and the hard length cap are checked. */
export function loginPasswordError(raw: string): string | null {
  if (raw.length === 0) return 'Enter your password.';
  if ([...raw].length > MAX_PASSWORD) return `Passwords are at most ${MAX_PASSWORD} characters.`;
  return null;
}

export function inviteError(raw: string): string | null {
  const c = raw.trim();
  if (c.length === 0) return 'Enter your invite code.';
  if (c.length > MAX_INVITE || !INVITE_RE.test(c)) return 'That does not look like an invite code.';
  return null;
}

export function emailError(raw: string): string | null {
  const e = raw.trim();
  if (e.length === 0) return null;
  if (e.length > MAX_EMAIL || !EMAIL_RE.test(e)) return 'That email address does not look right.';
  return null;
}
