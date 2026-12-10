// `npm run mock`: serve a sample patch root and fake API on http://127.0.0.1:8099.
// Login test/password, invite WELCOME-TEST, user "banned" for the ban path.
// MOCK_DROP_ONCE=1 cuts the first big download; MOCK_SPEED_KBPS throttles; MOCK_ROOT picks the patch root.
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { makeSamplePatchRoot, startMock } from './mock-server';

async function main(): Promise<void> {
  const root = process.env['MOCK_ROOT'] ?? path.join(os.tmpdir(), 'launcher-mock-root');
  const exists = await fs
    .stat(root)
    .then(() => true)
    .catch(() => false);
  if (!exists) await makeSamplePatchRoot(root);
  const h = await startMock({
    root,
    port: Number(process.env['MOCK_PORT'] ?? 8099),
    ...(process.env['MOCK_DROP_ONCE'] ? { dropOnceAt: 1024 * 1024 } : {}),
    ...(process.env['MOCK_SPEED_KBPS'] ? { speedKBps: Number(process.env['MOCK_SPEED_KBPS']) } : {}),
  });
  console.log(`mock server on ${h.url} (patch root ${root})`);
  console.log(`run the app against it:  LAUNCHER_SERVER=${h.url} npm run dev`);
}

main().catch((e) => {
  console.error(e);
  process.exit(1);
});
