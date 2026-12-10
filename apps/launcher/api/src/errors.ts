/** Error with an HTTP status and a machine-readable code. Serialised as {error, code, ...extra}. */
export class ApiError extends Error {
  constructor(
    public readonly status: number,
    public readonly code: string,
    message: string,
    public readonly extra: Record<string, unknown> = {},
    public readonly headers: Record<string, string> = {},
  ) {
    super(message);
    this.name = 'ApiError';
  }
}

export const errors = {
  invalidRequest: (msg: string) => new ApiError(400, 'invalid_request', msg),
  unauthorized: (msg = 'Not logged in') => new ApiError(401, 'unauthorized', msg),
  invalidCredentials: () => new ApiError(401, 'invalid_credentials', 'Invalid username or password'),
  banned: (reason: string, unbanDate: string | null) =>
    new ApiError(403, 'banned', 'This account is banned', { reason, unbanDate }),
  wrongPassword: () => new ApiError(403, 'wrong_password', 'Current password is incorrect'),
  invalidInvite: () => new ApiError(403, 'invalid_invite', 'That invite code is not valid or was already used'),
  usernameTaken: () => new ApiError(409, 'username_taken', 'That username is already taken'),
  reservedUsername: () => new ApiError(400, 'reserved_username', 'That username is not allowed'),
  rateLimited: (retryAfterSec: number, code = 'rate_limited') =>
    new ApiError(429, code, 'Too many attempts, try again later', { retryAfter: retryAfterSec }, {
      'Retry-After': String(retryAfterSec),
    }),
};
