import fs from 'node:fs/promises';
import type { AfterLaunch } from '../shared/types';
import { writeFileAtomic } from './atomicfile';

export interface ConfigData {
  wowFolder: string | null;
  afterLaunch: AfterLaunch;
}

const AFTER_LAUNCH: AfterLaunch[] = ['minimize', 'close', 'stay'];

export function normalizeConfig(raw: unknown): ConfigData {
  const o = (raw && typeof raw === 'object' ? raw : {}) as Record<string, unknown>;
  const folder = typeof o['wowFolder'] === 'string' && o['wowFolder'].length > 0 ? o['wowFolder'] : null;
  const after = AFTER_LAUNCH.includes(o['afterLaunch'] as AfterLaunch) ? (o['afterLaunch'] as AfterLaunch) : 'minimize';
  return { wowFolder: folder, afterLaunch: after };
}

/** Settings in userData/config.json. Tolerates a missing or corrupt file. */
export class ConfigStore {
  private data: ConfigData = normalizeConfig(null);

  constructor(private readonly file: string) {}

  async load(): Promise<ConfigData> {
    try {
      this.data = normalizeConfig(JSON.parse(await fs.readFile(this.file, 'utf8')));
    } catch {
      this.data = normalizeConfig(null);
    }
    return this.get();
  }

  get(): ConfigData {
    return { ...this.data };
  }

  async update(patch: Partial<ConfigData>): Promise<ConfigData> {
    this.data = normalizeConfig({ ...this.data, ...patch });
    await writeFileAtomic(this.file, JSON.stringify(this.data, null, 2));
    return this.get();
  }
}
