import fs from 'node:fs/promises';
import { removeQuiet, writeFileAtomic } from './atomicfile';

/** OS-backed encryption (Electron safeStorage: DPAPI on Windows). Null when unavailable. */
export interface Cipher {
  encrypt(plain: string): Promise<Buffer>;
  /** `reEncrypt`: the OS key was rotated; the stored data should be written again under the new key. */
  decrypt(data: Buffer): Promise<{ plain: string; reEncrypt?: boolean }>;
}

/**
 * Holds the session token. With a cipher it is also persisted, encrypted, to `file`; without one (for example Linux
 * with no keyring) it lives in memory only and the player logs in again after a restart.
 */
export class SessionStore {
  private token: string | null = null;

  constructor(
    private readonly file: string,
    private readonly cipher: Cipher | null,
  ) {}

  get persistent(): boolean {
    return this.cipher !== null;
  }

  get(): string | null {
    return this.token;
  }

  async load(): Promise<string | null> {
    if (!this.cipher) return null;
    try {
      const data = await fs.readFile(this.file);
      const { plain, reEncrypt } = await this.cipher.decrypt(data);
      this.token = plain.length > 0 ? plain : null;
      if (reEncrypt && this.token) await this.set(this.token);
    } catch {
      this.token = null;
    }
    return this.token;
  }

  async set(token: string): Promise<void> {
    this.token = token;
    if (this.cipher) {
      try {
        await writeFileAtomic(this.file, await this.cipher.encrypt(token));
      } catch {
        // Keep the in-memory session; persistence is best effort.
      }
    }
  }

  async clear(): Promise<void> {
    this.token = null;
    await removeQuiet(this.file);
  }
}
