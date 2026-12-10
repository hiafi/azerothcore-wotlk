import { describe, expect, it } from 'vitest';
import { loadConfig, parseRealmProbeMap } from '../src/config.js';
import { ApiError } from '../src/errors.js';
import { formatCode, generateCode, normalizeCode } from '../src/invites.js';
import { Lockout, RateLimiter } from '../src/rateLimit.js';
import { parseBearer } from '../src/sessions.js';
import {
  checkNewPassword,
  normalizeEmail,
  normalizeLoginUsername,
  normalizeUsername,
} from '../src/validation.js';

const code = (fn: () => unknown): string => {
  try {
    fn();
  } catch (e) {
    return e instanceof ApiError ? e.code : 'other';
  }
  return 'none';
};

describe('validation', () => {
  it('normalises and limits usernames (<= 17, letters and digits, no bot prefix)', () => {
    expect(normalizeUsername('  leetNoob ')).toBe('LEETNOOB');
    expect(normalizeUsername('A'.repeat(17))).toHaveLength(17);
    expect(code(() => normalizeUsername('A'.repeat(18)))).toBe('invalid_request');
    expect(code(() => normalizeUsername('a'))).toBe('invalid_request');
    expect(code(() => normalizeUsername('bad name'))).toBe('invalid_request');
    expect(code(() => normalizeUsername('x;drop'))).toBe('invalid_request');
    expect(code(() => normalizeUsername('Élan'))).toBe('invalid_request');
    expect(code(() => normalizeUsername('rndbot12'))).toBe('reserved_username');
    expect(code(() => normalizeUsername('RNDBOT'))).toBe('reserved_username');
    expect(code(() => normalizeUsername(5))).toBe('invalid_request');
  });

  it('limits passwords to 6..16 characters', () => {
    expect(checkNewPassword('abcdef')).toBe('abcdef');
    expect(checkNewPassword('a'.repeat(16))).toHaveLength(16);
    expect(code(() => checkNewPassword('short'))).toBe('invalid_request');
    expect(code(() => checkNewPassword('a'.repeat(17)))).toBe('invalid_request');
    expect(code(() => checkNewPassword(undefined))).toBe('invalid_request');
    expect(code(() => checkNewPassword('pässwort'))).toBe('invalid_request'); // non-ASCII: game/client may disagree
    expect(checkNewPassword('pass word!')).toBe('pass word!');
  });

  it('login username is only upper-cased (old accounts may break the registration rules)', () => {
    expect(normalizeLoginUsername('some-Old_name')).toBe('SOME-OLD_NAME');
    expect(code(() => normalizeLoginUsername(''))).toBe('invalid_credentials');
  });

  it('email is optional, validated and upper-cased', () => {
    expect(normalizeEmail(undefined)).toBe('');
    expect(normalizeEmail('')).toBe('');
    expect(normalizeEmail('a@b.co')).toBe('A@B.CO');
    expect(code(() => normalizeEmail('nope'))).toBe('invalid_request');
    expect(code(() => normalizeEmail('a'.repeat(70) + '@b.co'))).toBe('invalid_request');
  });
});

describe('invite codes', () => {
  it('generates 12 unambiguous characters and normalises user input', () => {
    const c = generateCode();
    expect(c).toMatch(/^[2-9A-HJKMNP-Z]{12}$/);
    expect(formatCode(c)).toMatch(/^.{4}-.{4}-.{4}$/);
    expect(normalizeCode(' abcd-efgh 1234 ')).toBe('ABCDEFGH1234');
    expect(normalizeCode(formatCode(c))).toBe(c);
  });
});

describe('parseBearer', () => {
  it('accepts only well-formed 43-char url-safe tokens', () => {
    const t = 'A'.repeat(43);
    expect(parseBearer(`Bearer ${t}`)).toBe(t);
    expect(parseBearer(`bearer ${t}`)).toBe(t);
    expect(parseBearer(`Basic ${t}`)).toBeNull();
    expect(parseBearer('Bearer short')).toBeNull();
    expect(parseBearer(undefined)).toBeNull();
    expect(parseBearer(`Bearer ${t}!`)).toBeNull();
  });
});

describe('RateLimiter', () => {
  it('allows max hits per window, then reports the wait, then resets', () => {
    let t = 1_000;
    const rl = new RateLimiter(3, 60_000, () => t);
    expect([rl.hit('ip'), rl.hit('ip'), rl.hit('ip')]).toEqual([0, 0, 0]);
    expect(rl.hit('ip')).toBe(60);
    expect(rl.hit('other')).toBe(0);
    t += 30_000;
    expect(rl.hit('ip')).toBe(30);
    t += 30_001;
    expect(rl.hit('ip')).toBe(0);
  });
});

describe('Lockout', () => {
  it('locks after N failures for the lock period, applies to any name, and success resets', () => {
    let t = 0;
    const lo = new Lockout(3, 900_000, () => t);
    lo.fail('GHOST');
    lo.fail('GHOST');
    expect(lo.lockedFor('GHOST')).toBe(0);
    lo.fail('GHOST');
    expect(lo.lockedFor('GHOST')).toBe(900);
    t += 899_000;
    expect(lo.lockedFor('GHOST')).toBe(1);
    t += 2_000;
    expect(lo.lockedFor('GHOST')).toBe(0);
    lo.fail('A');
    lo.fail('A');
    lo.success('A');
    lo.fail('A');
    lo.fail('A');
    expect(lo.lockedFor('A')).toBe(0);
  });
});

describe('config', () => {
  it('has the documented defaults', () => {
    const c = loadConfig({});
    expect(c).toMatchObject({
      port: 8080, dbHost: 'ac-database', dbUser: 'launcher', authDb: 'acore_auth', launcherDb: 'acore_launcher',
      charDbs: ['acore_characters'], expansion: 2, sessionDays: 30, ipLimitMax: 10, lockoutMax: 5, lockoutMinutes: 15,
      authCheckCacheMs: 15000, trustedProxies: [],
    });
  });
  it('parses lists and the probe map, and rejects bad schema names', () => {
    expect(loadConfig({ CHAR_DB: 'a, b' }).charDbs).toEqual(['a', 'b']);
    expect([...parseRealmProbeMap('1=ac-world:8085,2=other')]).toEqual([
      [1, { host: 'ac-world', port: 8085 }],
      [2, { host: 'other', port: undefined }],
    ]);
    expect(() => parseRealmProbeMap('x')).toThrow();
    expect(() => loadConfig({ AUTH_DB: 'a;drop' })).toThrow();
    expect(() => loadConfig({ PORT: 'abc' })).toThrow();
  });
});
