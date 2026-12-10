import path from 'node:path';
import { describe, expect, it } from 'vitest';
import { UnsafePathError, resolveInside, sanitizeManifestPath, toUrlPath } from '../src/main/pathsafe';

describe('sanitizeManifestPath', () => {
  it.each([
    'Data/patch-Z.mpq',
    'Interface/AddOns/My Addon/My Addon.toc',
    'dbc/Spell.dbc',
    'a/b/c.txt',
    'Data/enUS/realmlist.wtf',
    'Interface/AddOns/Recount/Locales/Recount-zhCN.lua',
  ])('accepts %s', (p) => {
    expect(sanitizeManifestPath(p)).toBe(p);
  });

  it.each([
    ['empty', ''],
    ['absolute', '/etc/passwd'],
    ['windows absolute', 'C:/Windows/system32/x.dll'],
    ['drive relative', 'C:foo'],
    ['unc', '//server/share/x'],
    ['backslash', 'Data\\patch.mpq'],
    ['backslash unc', '\\\\server\\share'],
    ['parent', '../evil.dll'],
    ['nested parent', 'Data/../../evil.dll'],
    ['dot segment', 'Data/./x'],
    ['empty segment', 'Data//x'],
    ['trailing slash', 'Data/'],
    ['ntfs stream', 'Data/x.txt:evil'],
    ['reserved con', 'Data/CON'],
    ['reserved with ext', 'Data/nul.txt'],
    ['reserved com1', 'com1'],
    ['reserved lpt9', 'x/LPT9.dat'],
    ['trailing dot', 'Data/x.'],
    ['trailing space', 'Data/x '],
    ['control char', 'Data/x\u0001y'],
    ['newline', 'Data/x\ny'],
    ['pipe', 'Data/a|b'],
    ['wildcard', 'Data/*.mpq'],
    ['question mark', 'Data/x?.mpq'],
    ['part suffix', 'Data/patch-Z.mpq.part'],
    ['part json suffix', 'Data/patch-Z.mpq.part.json'],
    ['part suffix upper', 'Data/patch-Z.mpq.PART'],
    ['too long', 'a/'.repeat(250) + 'b'],
  ])('rejects %s', (_name, p) => {
    expect(() => sanitizeManifestPath(p)).toThrow(UnsafePathError);
  });
});

describe('resolveInside', () => {
  const root = path.resolve('/games/wow');
  it('joins under the root', () => {
    expect(resolveInside(root, 'Data/x.mpq')).toBe(path.join(root, 'Data', 'x.mpq'));
  });
  it('rejects escapes even if sanitising were skipped', () => {
    expect(() => resolveInside(root, '../x')).toThrow(UnsafePathError);
    expect(() => resolveInside(root, 'a/../../x')).toThrow(UnsafePathError);
  });
  it('rejects the root itself', () => {
    expect(() => resolveInside(root, '.')).toThrow(UnsafePathError);
  });
  it('does not confuse a sibling folder sharing the prefix', () => {
    expect(() => resolveInside(root, '../wow2/x')).toThrow(UnsafePathError);
  });
});

describe('toUrlPath', () => {
  it('encodes each segment, not the slashes', () => {
    expect(toUrlPath('Interface/AddOns/My Addon/a#b.lua')).toBe('Interface/AddOns/My%20Addon/a%23b.lua');
  });
});
