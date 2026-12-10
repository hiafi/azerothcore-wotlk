// Server settings: build-time constants, with environment overrides honoured ONLY in unpackaged (dev/test) runs.

export interface RuntimeConfig {
  server: string;
  realmlistHost: string;
  name: string;
  /** Dev only: use this folder as the WoW folder default instead of the exe's folder. */
  devWowDir: string | null;
  /** Dev only: stand-in for PORTABLE_EXECUTABLE_FILE so the self-update can be exercised unpackaged. */
  devPortableFile: string | null;
  /** Dev only: run Wow.exe through this wrapper (for example `wine`). */
  wowWrapper: string | null;
}

export function resolveRuntimeConfig(
  packaged: boolean,
  env: NodeJS.ProcessEnv,
  built: { server: string; realmlist: string; name: string },
): RuntimeConfig {
  let server = built.server;
  let realmlist = built.realmlist;
  const dev = !packaged;
  if (dev && env['LAUNCHER_SERVER']) {
    server = env['LAUNCHER_SERVER'];
    realmlist = env['LAUNCHER_REALMLIST'] || safeHostname(server) || realmlist;
  }
  server = server.replace(/\/+$/, '');
  let url: URL;
  try {
    url = new URL(server);
  } catch {
    throw new Error(`Invalid server URL: ${server}`);
  }
  if (packaged && url.protocol !== 'https:') throw new Error('A packaged launcher must use an https server URL.');
  if (url.protocol !== 'https:' && url.protocol !== 'http:') throw new Error(`Invalid server URL: ${server}`);
  return {
    server,
    realmlistHost: realmlist,
    name: built.name,
    devWowDir: dev ? env['LAUNCHER_WOW_DIR'] || null : null,
    devPortableFile: dev ? env['LAUNCHER_DEV_PORTABLE_FILE'] || null : null,
    wowWrapper: dev ? env['LAUNCHER_WOW_WRAPPER'] || null : null,
  };
}

function safeHostname(server: string): string | null {
  try {
    return new URL(server).hostname;
  } catch {
    return null;
  }
}
