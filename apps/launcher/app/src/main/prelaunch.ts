import { UserError } from './errors';
import type { Logger } from './logger';
import { nullLogger } from './logger';
import type { CacheWipeResult } from './realmlist';
import { stripConfigRealmlist, wipeCache, writeRealmlists } from './realmlist';

export interface PrelaunchResult {
  locales: number;
  configChanged: boolean;
  cache: CacheWipeResult | 'skipped';
}

/**
 * Everything that must be true right before Wow.exe starts: realmlist.wtf in every locale folder points at our
 * server (aborts the launch when it cannot be written: never start the client pointing at the wrong realm), no
 * `SET realmlist` override in WTF/Config.wtf, and the Cache/ folder gone on every launch (server-side item and NPC
 * changes go stale in the WDB cache without any patch file changing). The wipe is skipped, with a message, when WoW
 * is running (the client holds those files).
 */
export async function prelaunch(opts: {
  root: string;
  realmlistHost: string;
  wowRunning: boolean;
  logger?: Logger;
}): Promise<PrelaunchResult> {
  const log = opts.logger ?? nullLogger;
  let locales: number;
  try {
    locales = await writeRealmlists(opts.root, opts.realmlistHost);
  } catch (e) {
    log.error('realmlist write failed', e);
    throw new UserError('Could not write realmlist.wtf. Check that the game folder is writable.');
  }
  if (locales === 0) {
    throw new UserError('No locale folder (such as Data/enUS) found in the game folder. Is this a full WoW install?');
  }
  let configChanged: boolean;
  try {
    configChanged = await stripConfigRealmlist(opts.root);
  } catch (e) {
    log.error('Config.wtf update failed', e);
    throw new UserError('Could not update WTF/Config.wtf. Check that the game folder is writable.');
  }
  let cache: PrelaunchResult['cache'];
  if (opts.wowRunning) {
    cache = 'skipped';
    log.warn('WoW is running: Cache folder not cleared');
  } else {
    cache = await wipeCache(opts.root);
    if (cache === 'failed') log.warn('Cache folder could not be fully cleared');
  }
  return { locales, configChanged, cache };
}
