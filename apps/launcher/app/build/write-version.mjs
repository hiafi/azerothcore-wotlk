// Writes dist/version.json ({version, sha256, size}) next to the built dist/Launcher.exe: the self-update feed.
// Publish both files together under <server>/launcher/.
import { createHash } from 'node:crypto';
import { readFileSync, statSync, writeFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const exe = path.join(root, 'dist', 'Launcher.exe');
const version = JSON.parse(readFileSync(path.join(root, 'package.json'), 'utf8')).version;
const buf = readFileSync(exe);
const info = { version, sha256: createHash('sha256').update(buf).digest('hex'), size: statSync(exe).size };
writeFileSync(path.join(root, 'dist', 'version.json'), JSON.stringify(info) + '\n');
console.log(`dist/version.json: ${JSON.stringify(info)}`);
