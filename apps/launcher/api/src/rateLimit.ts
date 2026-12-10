/** Fixed-window per-key counter, in memory (per process). */
export class RateLimiter {
  private readonly hits = new Map<string, { count: number; resetAt: number }>();

  constructor(
    private readonly max: number,
    private readonly windowMs: number,
    private readonly now: () => number = Date.now,
    private readonly maxKeys = 50_000,
  ) {}

  /** Records an attempt. Returns 0 if allowed, else the seconds until the window resets. */
  hit(key: string): number {
    const t = this.now();
    this.sweepIfLarge(t);
    let e = this.hits.get(key);
    if (!e || e.resetAt <= t) {
      e = { count: 0, resetAt: t + this.windowMs };
      this.hits.set(key, e);
    }
    e.count++;
    return e.count > this.max ? Math.max(1, Math.ceil((e.resetAt - t) / 1000)) : 0;
  }

  private sweepIfLarge(t: number): void {
    if (this.hits.size < this.maxKeys) return;
    for (const [k, e] of this.hits) if (e.resetAt <= t) this.hits.delete(k);
    if (this.hits.size >= this.maxKeys) this.hits.clear(); // under attack: forget rather than grow
  }
}

/** Failed-login lockout per (upper-cased) username, applies to unknown names too so it cannot enumerate accounts. */
export class Lockout {
  private readonly entries = new Map<string, { failures: number; lockedUntil: number; lastFailure: number }>();

  constructor(
    private readonly maxFailures: number,
    private readonly lockMs: number,
    private readonly now: () => number = Date.now,
    private readonly maxKeys = 50_000,
  ) {}

  /** Seconds remaining if locked, else 0. */
  lockedFor(key: string): number {
    const e = this.entries.get(key);
    if (!e) return 0;
    const t = this.now();
    if (e.lockedUntil > t) return Math.ceil((e.lockedUntil - t) / 1000);
    if (e.lockedUntil !== 0) this.entries.delete(key); // lock expired: start fresh
    else if (t - e.lastFailure > this.lockMs) this.entries.delete(key); // stale partial count
    return 0;
  }

  fail(key: string): void {
    const t = this.now();
    if (this.entries.size >= this.maxKeys) this.entries.clear();
    let e = this.entries.get(key);
    if (!e || (e.lockedUntil === 0 && t - e.lastFailure > this.lockMs)) {
      e = { failures: 0, lockedUntil: 0, lastFailure: t };
      this.entries.set(key, e);
    }
    e.failures++;
    e.lastFailure = t;
    if (e.failures >= this.maxFailures) e.lockedUntil = t + this.lockMs;
  }

  success(key: string): void {
    this.entries.delete(key);
  }
}
