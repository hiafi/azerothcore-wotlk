import { describe, expect, it } from 'vitest';
import {
  ArgError,
  parseAfterLaunch,
  parseEmail,
  parsePassword,
  parsePatchMode,
  parseUsername,
  parseWindowControl,
} from '../src/main/args';
import { HttpError, SessionExpiredError, UserError, toErrorView } from '../src/main/errors';
import { AbortedError } from '../src/main/hashing';
import { ManifestError } from '../src/main/manifest';
import { isWowRunning, parseTasklist } from '../src/main/gameprocess';
import { resolveRuntimeConfig } from '../src/main/runtimeconfig';
import { emailError, inviteError, loginPasswordError, newPasswordError, usernameError } from '../src/shared/validation';

describe('validation', () => {
  it('username rules', () => {
    expect(usernameError('a')).toMatch(/at least/);
    expect(usernameError('x'.repeat(18))).toMatch(/at most/);
    expect(usernameError('bad name')).toMatch(/letters and digits/);
    expect(usernameError('Good1')).toBeNull();
  });
  it('password rules count characters', () => {
    expect(newPasswordError('12345')).toMatch(/at least/);
    expect(newPasswordError('1'.repeat(17))).toMatch(/at most/);
    expect(newPasswordError('pass!word')).toBeNull();
    expect(newPasswordError('pässwort')).toMatch(/plain/);
    expect(loginPasswordError('')).toMatch(/Enter/);
    expect(loginPasswordError('x'.repeat(17))).toMatch(/at most/);
    expect(loginPasswordError('a')).toBeNull();
  });
  it('invite and email', () => {
    expect(inviteError('')).toMatch(/Enter/);
    expect(inviteError('WELCOME-TEST')).toBeNull();
    expect(inviteError('ABCD EFGH IJKL')).toBeNull();
    expect(inviteError('bad!code')).not.toBeNull();
    expect(emailError('')).toBeNull();
    expect(emailError('nope')).not.toBeNull();
    expect(emailError('a@b.co')).toBeNull();
  });
});

describe('IPC argument parsing', () => {
  it('accepts well-typed values', () => {
    expect(parseUsername('abc')).toBe('abc');
    expect(parsePatchMode('play')).toBe('play');
    expect(parseAfterLaunch('stay')).toBe('stay');
    expect(parseWindowControl('minimize')).toBe('minimize');
    expect(parseEmail(undefined)).toBeUndefined();
    expect(parseEmail('a@b.c')).toBe('a@b.c');
  });
  it('rejects wrong types, sizes and enum values', () => {
    expect(() => parseUsername(5)).toThrow(ArgError);
    expect(() => parseUsername({})).toThrow(ArgError);
    expect(() => parsePassword('x'.repeat(500))).toThrow(ArgError);
    expect(() => parsePatchMode('format-c')).toThrow(ArgError);
    expect(() => parsePatchMode(undefined)).toThrow(ArgError);
    expect(() => parseAfterLaunch('explode')).toThrow(ArgError);
    expect(() => parseWindowControl('maximize')).toThrow(ArgError);
  });
});

describe('toErrorView', () => {
  it('shows API messages and the ban reason', () => {
    expect(toErrorView(new HttpError(401, 'Invalid username or password', 'invalid_credentials'))).toEqual({
      message: 'Invalid username or password',
      status: 401,
      code: 'invalid_credentials',
    });
    expect(toErrorView(new HttpError(403, 'This account is banned', 'banned', { reason: 'cheating' })).message).toBe(
      'This account is banned: cheating',
    );
  });
  it('maps known cases and never leaks stacks', () => {
    expect(toErrorView(new SessionExpiredError()).code).toBe('session_expired');
    expect(toErrorView(new UserError('Close WoW')).message).toBe('Close WoW');
    expect(toErrorView(new AbortedError()).code).toBe('cancelled');
    expect(toErrorView(new ManifestError('bad')).code).toBe('bad_manifest');
    expect(toErrorView(Object.assign(new Error('x'), { code: 'ENOSPC' })).message).toMatch(/disk is full/);
    expect(toErrorView(Object.assign(new Error('x'), { code: 'EACCES' })).message).toMatch(/Permission denied/);
    expect(toErrorView(Object.assign(new TypeError('fetch failed'), { cause: { code: 'ECONNREFUSED' } })).code).toBe(
      'network',
    );
    const unknown = toErrorView(new Error('secret path /home/x'));
    expect(unknown.message).not.toMatch(/secret/);
  });
});

describe('parseTasklist', () => {
  it('detects Wow.exe in CSV output', () => {
    expect(parseTasklist('"Wow.exe","1234","Console","1","250,000 K"\r\n')).toBe(true);
    expect(parseTasklist('"WOW.EXE","1","Console","1","1 K"')).toBe(true);
  });
  it('ignores the no-task message and other processes', () => {
    expect(parseTasklist('INFO: No tasks are running which match the specified criteria.\r\n')).toBe(false);
    expect(parseTasklist('"Wow-64.exe","1","Console","1","1 K"')).toBe(false);
    expect(parseTasklist('"notwow.exe","1"')).toBe(false);
    expect(parseTasklist('')).toBe(false);
  });
});

describe('portable build config', () => {
  it('unpacks every launch into its own folder (never the fixed per-build %TEMP% folder)', async () => {
    const { createRequire } = await import('node:module');
    const cfg = createRequire(import.meta.url)('../electron-builder.config.cjs') as {
      portable: { unpackDirName?: unknown };
    };
    // `true` is what makes electron-builder 26.x leave UNPACK_DIR_NAME undefined (see the config comment)
    expect(cfg.portable.unpackDirName).toBe(true);
  });
});

describe('isWowRunning', () => {
  const ok = (stdout: string) => async () => ({ code: 0, stdout });
  it('reads tasklist and pgrep results', async () => {
    expect(await isWowRunning('win32', ok('"Wow.exe","1","Console","1","1 K"'))).toBe(true);
    expect(await isWowRunning('win32', ok('INFO: No tasks are running which match the specified criteria.'))).toBe(
      false,
    );
    expect(await isWowRunning('linux', async () => ({ code: 0, stdout: '123\n' }))).toBe(true);
    expect(await isWowRunning('linux', async () => ({ code: 1, stdout: '' }))).toBe(false);
  });
  it('fails closed when the process list cannot be read', async () => {
    await expect(isWowRunning('win32', async () => ({ code: 1, stdout: '' }))).rejects.toThrow(/Could not check/);
    await expect(isWowRunning('linux', async () => ({ code: 127, stdout: '' }))).rejects.toThrow(/Could not check/);
  });
});

describe('resolveRuntimeConfig', () => {
  const built = { server: 'https://play.example.org/', realmlist: 'play.example.org', name: 'Launcher' };
  it('uses the built-in server when packaged and ignores env overrides', () => {
    const c = resolveRuntimeConfig(true, { LAUNCHER_SERVER: 'http://evil.example', LAUNCHER_WOW_WRAPPER: 'rm' }, built);
    expect(c.server).toBe('https://play.example.org');
    expect(c.wowWrapper).toBeNull();
    expect(c.devWowDir).toBeNull();
  });
  it('allows env overrides (even http) in dev runs', () => {
    const c = resolveRuntimeConfig(
      false,
      { LAUNCHER_SERVER: 'http://127.0.0.1:9000', LAUNCHER_WOW_DIR: '/tmp/w' },
      built,
    );
    expect(c.server).toBe('http://127.0.0.1:9000');
    expect(c.realmlistHost).toBe('127.0.0.1');
    expect(c.devWowDir).toBe('/tmp/w');
  });
  it('refuses a plain-http packaged build', () => {
    expect(() => resolveRuntimeConfig(true, {}, { ...built, server: 'http://x.example' })).toThrow(/https/);
  });
  it('refuses a non-URL server', () => {
    expect(() => resolveRuntimeConfig(false, {}, { ...built, server: 'nope' })).toThrow(/Invalid/);
  });
});
