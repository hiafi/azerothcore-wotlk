import type { ErrorView } from '../shared/types';
import { AbortedError } from './hashing';
import { ManifestError } from './manifest';
import { UnsafePathError } from './pathsafe';

/** An HTTP error from the account API or the patch server. */
export class HttpError extends Error {
  constructor(
    public readonly status: number,
    message: string,
    public readonly code?: string,
    public readonly extra: Record<string, unknown> = {},
  ) {
    super(message);
    this.name = 'HttpError';
  }
}

/** 401/403 on a patch request: the session is dead. */
export class SessionExpiredError extends Error {
  constructor(message = 'Your session has expired. Please log in again.') {
    super(message);
    this.name = 'SessionExpiredError';
  }
}

/** A problem the player must fix before anything else (WoW running, no folder, ...). */
export class UserError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'UserError';
  }
}

const NETWORK_CODES = new Set([
  'ENOTFOUND',
  'ECONNREFUSED',
  'ECONNRESET',
  'ETIMEDOUT',
  'EAI_AGAIN',
  'EHOSTUNREACH',
  'ENETUNREACH',
  'UND_ERR_CONNECT_TIMEOUT',
  'UND_ERR_SOCKET',
  'UND_ERR_HEADERS_TIMEOUT',
  'UND_ERR_BODY_TIMEOUT',
  'CERT_HAS_EXPIRED',
  'DEPTH_ZERO_SELF_SIGNED_CERT',
]);

function errnoCode(e: unknown): string | undefined {
  const err = e as { code?: unknown; cause?: { code?: unknown } } | null;
  const c = err?.code ?? err?.cause?.code;
  return typeof c === 'string' ? c : undefined;
}

export function isNetworkError(e: unknown): boolean {
  const code = errnoCode(e);
  if (code && NETWORK_CODES.has(code)) return true;
  if (e instanceof TypeError && /fetch failed/i.test(e.message)) return true;
  return e instanceof Error && (e.name === 'TimeoutError' || /timed out|stalled/i.test(e.message));
}

/** Maps any thrown value to a display-safe message (never a stack trace). */
export function toErrorView(e: unknown): ErrorView {
  if (e instanceof HttpError) {
    let message = e.message;
    const reason = e.extra['reason'];
    if (e.code === 'banned' && typeof reason === 'string' && reason) message += `: ${reason}`;
    return { message, status: e.status, ...(e.code ? { code: e.code } : {}) };
  }
  if (e instanceof SessionExpiredError) return { message: e.message, code: 'session_expired', status: 401 };
  if (e instanceof UserError) return { message: e.message, code: 'user' };
  if (e instanceof AbortedError) return { message: 'Cancelled.', code: 'cancelled' };
  if (e instanceof ManifestError || e instanceof UnsafePathError) {
    return { message: `The patch server sent an invalid file list: ${e.message}`, code: 'bad_manifest' };
  }
  if (isNetworkError(e)) {
    return { message: 'Could not reach the server. Check your internet connection and try again.', code: 'network' };
  }
  const code = errnoCode(e);
  switch (code) {
    case 'ENOSPC':
      return { message: 'The disk is full. Free some space and try again.', code };
    case 'EACCES':
    case 'EPERM':
      return {
        message: 'Permission denied writing to the game folder. Close WoW, or run from a folder you can write to.',
        code,
      };
    case 'EBUSY':
      return { message: 'A file is in use. Close WoW and try again.', code };
    case 'ENOENT':
      return { message: 'A file or folder was not found.', code };
    default:
      break;
  }
  return { message: 'Something went wrong. See the log file for details.', code: 'unknown' };
}
