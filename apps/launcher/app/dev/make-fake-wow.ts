// A fake WoW folder for dev runs and the smoke test. `Wow.exe` is a shell script that records how it was started, so
// this only works on Linux/macOS (the real Windows launch cannot be exercised here).
import fs from 'node:fs/promises';
import path from 'node:path';

export async function makeFakeWow(dir: string): Promise<void> {
  const w = async (rel: string, data: string, mode?: number) => {
    const f = path.join(dir, ...rel.split('/'));
    await fs.mkdir(path.dirname(f), { recursive: true });
    await fs.writeFile(f, data, mode ? { mode } : undefined);
  };
  await w('Wow.exe', `#!/bin/sh\necho "started in $(pwd)" > "$(pwd)/wow-started.txt"\n`, 0o755);
  await w('Data/enUS/realmlist.wtf', 'set realmlist old.example.org\r\n');
  await w('Data/enUS/stale-locale-file.txt', 'x');
  await w('WTF/Config.wtf', 'SET locale "enUS"\nSET realmlist "override.example.org"\nSET gxResolution "1920x1080"\n');
  await w('Cache/WDB/enUS/itemcache.wdb', 'stale item cache');
}
