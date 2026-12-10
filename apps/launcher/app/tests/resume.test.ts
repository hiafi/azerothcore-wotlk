import { describe, expect, it } from 'vitest';
import { decideResume, parseContentRange, parseSidecar } from '../src/main/resume';

const entry = { sha256: 'a'.repeat(64), size: 1000 };
const side = { sha256: 'a'.repeat(64), size: 1000 };

describe('decideResume', () => {
  it('starts fresh without a part', () => {
    expect(decideResume(null, side, entry)).toEqual({ kind: 'fresh' });
    expect(decideResume(0, side, entry)).toEqual({ kind: 'fresh' });
  });
  it('starts fresh without a sidecar', () => {
    expect(decideResume(400, null, entry)).toEqual({ kind: 'fresh' });
  });
  it('starts fresh when the sidecar names another version', () => {
    expect(decideResume(400, { ...side, sha256: 'b'.repeat(64) }, entry)).toEqual({ kind: 'fresh' });
    expect(decideResume(400, { ...side, size: 999 }, entry)).toEqual({ kind: 'fresh' });
  });
  it('starts fresh when the part is larger than the file', () => {
    expect(decideResume(1001, side, entry)).toEqual({ kind: 'fresh' });
  });
  it('resumes a matching partial', () => {
    expect(decideResume(400, side, entry)).toEqual({ kind: 'resume', offset: 400 });
  });
  it('verifies a part that is already full size', () => {
    expect(decideResume(1000, side, entry)).toEqual({ kind: 'verify', offset: 1000 });
  });
  it('compares the sidecar hash case-insensitively via parseSidecar', () => {
    const parsed = parseSidecar(JSON.stringify({ sha256: 'A'.repeat(64), size: 1000 }));
    expect(decideResume(10, parsed, entry)).toEqual({ kind: 'resume', offset: 10 });
  });
});

describe('parseSidecar', () => {
  it('rejects junk', () => {
    expect(parseSidecar('not json')).toBeNull();
    expect(parseSidecar('{"sha256":1,"size":"x"}')).toBeNull();
    expect(parseSidecar('null')).toBeNull();
  });
});

describe('parseContentRange', () => {
  it('parses ranges', () => {
    expect(parseContentRange('bytes 100-199/1000')).toEqual({ start: 100, end: 199, total: 1000 });
    expect(parseContentRange('bytes 0-9/*')).toEqual({ start: 0, end: 9, total: null });
  });
  it('rejects junk', () => {
    expect(parseContentRange(null)).toBeNull();
    expect(parseContentRange('bytes */1000')).toBeNull();
    expect(parseContentRange('items 1-2/3')).toBeNull();
  });
});
