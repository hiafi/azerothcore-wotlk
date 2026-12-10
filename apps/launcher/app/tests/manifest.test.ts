import { describe, expect, it } from 'vitest';
import { ManifestError, isIgnoredEntry, parseManifest } from '../src/main/manifest';

const H1 = 'a'.repeat(64);
const H2 = 'B'.repeat(64);

describe('parseManifest', () => {
  it('parses lines, lower-cases hashes, tolerates CRLF and blank lines', () => {
    const out = parseManifest(`Data/a.mpq|${H1}|10\r\n\r\ndbc/Spell.dbc|${H2}|0\r\n`);
    expect(out).toEqual([
      { path: 'Data/a.mpq', sha256: H1, size: 10 },
      { path: 'dbc/Spell.dbc', sha256: H2.toLowerCase(), size: 0 },
    ]);
  });

  it('handles spaces in paths (split from the right)', () => {
    const out = parseManifest(`Interface/AddOns/My Addon/My Addon.toc|${H1}|5\n`);
    expect(out[0]?.path).toBe('Interface/AddOns/My Addon/My Addon.toc');
  });

  it('keeps addon entries (the whole manifest is checked)', () => {
    expect(parseManifest(`Interface/AddOns/X/X.toc|${H1}|1\n`)).toHaveLength(1);
  });

  it('ignores the launcher feed folder and manifest.txt itself', () => {
    const out = parseManifest(
      `launcher/Launcher.exe|${H1}|9\nLauncher/version.json|${H1}|9\nmanifest.txt|${H1}|9\nData/a|${H1}|1\n`,
    );
    expect(out.map((e) => e.path)).toEqual(['Data/a']);
    expect(isIgnoredEntry('launcher/x')).toBe(true);
    expect(isIgnoredEntry('Data/launcher/x')).toBe(false);
  });

  it.each([
    ['too few fields', 'Data/a.mpq|10'],
    ['no separators', 'Data/a.mpq'],
    ['short hash', `Data/a|${'a'.repeat(63)}|1`],
    ['non-hex hash', `Data/a|${'g'.repeat(64)}|1`],
    ['negative size', `Data/a|${H1}|-1`],
    ['float size', `Data/a|${H1}|1.5`],
    ['huge size', `Data/a|${H1}|99999999999999999999`],
    ['empty size', `Data/a|${H1}|`],
    ['traversal', `../a|${H1}|1`],
    ['absolute', `/a|${H1}|1`],
    ['pipe in path', `Data/a|b|${H1}|1`],
    ['empty path', `|${H1}|1`],
  ])('rejects %s', (_n, line) => {
    expect(() => parseManifest(line)).toThrow(ManifestError);
  });

  it('rejects the whole manifest when one line is bad', () => {
    expect(() => parseManifest(`Data/ok|${H1}|1\n../bad|${H1}|1\n`)).toThrow(ManifestError);
  });

  it('rejects duplicate paths, case-insensitively', () => {
    expect(() => parseManifest(`Data/A.mpq|${H1}|1\nData/a.mpq|${H1}|1\n`)).toThrow(/duplicate/);
  });

  it('names the offending line', () => {
    expect(() => parseManifest(`Data/ok|${H1}|1\nbroken\n`)).toThrow(/line 2/);
  });
});
