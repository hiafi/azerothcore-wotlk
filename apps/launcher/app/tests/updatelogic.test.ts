import { describe, expect, it } from 'vitest';
import {
  UpdateFeedError,
  compareVersions,
  decideUpdate,
  parseVersion,
  parseVersionJson,
  updatePaths,
  verifyDownload,
} from '../src/main/updatelogic';

const H = 'a'.repeat(64);
const info = (version: string) => ({ version, sha256: H, size: 1000 });

describe('parseVersionJson', () => {
  it('accepts the feed shape and lower-cases the hash', () => {
    expect(parseVersionJson(JSON.stringify({ version: '1.2.3', sha256: H.toUpperCase(), size: 5 }))).toEqual({
      version: '1.2.3',
      sha256: H,
      size: 5,
    });
  });
  it.each([
    ['not json', 'nope'],
    ['no version', '{"sha256":"' + H + '","size":5}'],
    ['bad version', '{"version":"1.2.3-beta","sha256":"' + H + '","size":5}'],
    ['short hash', '{"version":"1.0.0","sha256":"abc","size":5}'],
    ['string size', '{"version":"1.0.0","sha256":"' + H + '","size":"5"}'],
    ['zero size', '{"version":"1.0.0","sha256":"' + H + '","size":0}'],
    ['negative size', '{"version":"1.0.0","sha256":"' + H + '","size":-4}'],
    ['huge size', '{"version":"1.0.0","sha256":"' + H + '","size":99999999999}'],
    ['null', 'null'],
    ['array', '[]'],
  ])('rejects %s', (_n, text) => {
    expect(() => parseVersionJson(text)).toThrow(UpdateFeedError);
  });
});

describe('versions', () => {
  it('parses 1 to 4 numeric parts only', () => {
    expect(parseVersion('1')).toEqual([1]);
    expect(parseVersion('1.2.3.4')).toEqual([1, 2, 3, 4]);
    expect(parseVersion('1.2.3.4.5')).toBeNull();
    expect(parseVersion('v1.0')).toBeNull();
    expect(parseVersion('1..2')).toBeNull();
    expect(parseVersion('')).toBeNull();
  });
  it('compares numerically, not as text', () => {
    expect(compareVersions('1.10.0', '1.9.0')).toBe(1);
    expect(compareVersions('1.0.0', '1.0.1')).toBe(-1);
    expect(compareVersions('1.0', '1.0.0')).toBe(0);
    expect(compareVersions('2', '1.99.99')).toBe(1);
  });
});

describe('decideUpdate', () => {
  const exe = 'C:/Games/WoW/Launcher.exe';
  it('does nothing when not the portable exe (no network either)', () => {
    expect(decideUpdate({ current: '1.0.0', info: info('2.0.0'), portableFile: null, writable: true })).toEqual({
      action: 'none',
      reason: 'unpackaged',
    });
  });
  it('skips the check right after an update', () => {
    expect(
      decideUpdate({ current: '1.0.0', info: info('2.0.0'), portableFile: exe, writable: true, justUpdated: true }),
    ).toEqual({ action: 'none', reason: 'skipped-after-update' });
  });
  it('same or older remote version: no update (no downgrade)', () => {
    expect(decideUpdate({ current: '1.0.0', info: info('1.0.0'), portableFile: exe, writable: true }).action).toBe(
      'none',
    );
    expect(decideUpdate({ current: '1.1.0', info: info('1.0.9'), portableFile: exe, writable: true })).toEqual({
      action: 'none',
      reason: 'remote-older',
    });
  });
  it('newer remote and writable: update', () => {
    expect(decideUpdate({ current: '1.0.0', info: info('1.0.1'), portableFile: exe, writable: true })).toEqual({
      action: 'update',
      info: info('1.0.1'),
    });
  });
  it('newer remote but folder not writable: unavailable, with the version', () => {
    expect(decideUpdate({ current: '1.0.0', info: info('1.0.1'), portableFile: exe, writable: false })).toEqual({
      action: 'unavailable',
      reason: 'not-writable',
      version: '1.0.1',
    });
  });
  it('writability unknown (not probed yet) does not block the first decision', () => {
    expect(decideUpdate({ current: '1.0.0', info: info('1.0.1'), portableFile: exe, writable: null }).action).toBe(
      'update',
    );
  });
  it('no feed info: nothing to do', () => {
    expect(decideUpdate({ current: '1.0.0', info: null, portableFile: exe, writable: true }).action).toBe('none');
  });
});

describe('verifyDownload and updatePaths', () => {
  it('flags size and hash mismatches', () => {
    expect(verifyDownload({ size: 1000, sha256: H }, info('1.0.0'))).toBeNull();
    expect(verifyDownload({ size: 999, sha256: H }, info('1.0.0'))).toMatch(/size/);
    expect(verifyDownload({ size: 1000, sha256: 'b'.repeat(64) }, info('1.0.0'))).toMatch(/hash/);
    expect(verifyDownload({ size: 1000, sha256: H.toUpperCase() }, info('1.0.0'))).toBeNull();
  });
  it('puts .new and .old beside the real exe', () => {
    expect(updatePaths('/x/Launcher.exe')).toEqual({ newPath: '/x/Launcher.exe.new', oldPath: '/x/Launcher.exe.old' });
  });
});
