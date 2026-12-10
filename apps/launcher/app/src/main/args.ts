// Validation of everything the renderer sends over IPC. The renderer is not trusted: types and sizes are checked here.
import type { AfterLaunch, PatchMode, WindowControl } from '../shared/types';

export class ArgError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'ArgError';
  }
}

function str(v: unknown, name: string, max: number): string {
  if (typeof v !== 'string') throw new ArgError(`${name} must be a string`);
  if (v.length > max) throw new ArgError(`${name} is too long`);
  return v;
}

export const parseUsername = (v: unknown) => str(v, 'username', 64);
export const parsePassword = (v: unknown) => str(v, 'password', 128);
export const parseInvite = (v: unknown) => str(v, 'invite code', 128);
export const parseEmail = (v: unknown): string | undefined =>
  v === undefined || v === null ? undefined : str(v, 'email', 128);

const PATCH_MODES: PatchMode[] = ['check', 'update', 'verify', 'play'];
export function parsePatchMode(v: unknown): PatchMode {
  if (typeof v === 'string' && (PATCH_MODES as string[]).includes(v)) return v as PatchMode;
  throw new ArgError('bad patch mode');
}

const AFTER: AfterLaunch[] = ['minimize', 'close', 'stay'];
export function parseAfterLaunch(v: unknown): AfterLaunch {
  if (typeof v === 'string' && (AFTER as string[]).includes(v)) return v as AfterLaunch;
  throw new ArgError('bad value');
}

export function parseWindowControl(v: unknown): WindowControl {
  if (v === 'minimize' || v === 'close') return v;
  throw new ArgError('bad window action');
}
