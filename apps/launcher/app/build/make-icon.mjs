// Generates build/icon.png (512x512): a placeholder moon over a night-sky disc. No dependencies: writes the PNG by
// hand (zlib + CRC). Replace build/icon.png with real art when there is some; electron-builder converts it for Windows.
import { deflateSync } from 'node:zlib';
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const N = 512;
const px = Buffer.alloc(N * N * 4);
const mix = (a, b, t) => a + (b - a) * Math.min(1, Math.max(0, t));
for (let y = 0; y < N; y++) {
  for (let x = 0; x < N; x++) {
    const o = (y * N + x) * 4;
    const dx = x - N / 2 + 0.5;
    const dy = y - N / 2 + 0.5;
    const r = Math.hypot(dx, dy);
    // Rounded square background with a vertical sky gradient.
    const inside =
      Math.abs(dx) < 236 &&
      Math.abs(dy) < 236 &&
      Math.hypot(Math.max(0, Math.abs(dx) - 176), Math.max(0, Math.abs(dy) - 176)) < 60;
    if (!inside) continue;
    const t = y / N;
    let rr = mix(11, 43, t);
    let gg = mix(16, 53, t);
    let bb = mix(32, 86, t);
    // Moon with a soft glow.
    const mx = x - 330;
    const my = y - 190;
    const md = Math.hypot(mx, my);
    const glow = Math.max(0, 1 - md / 170) ** 2 * 0.35;
    rr = mix(rr, 240, glow);
    gg = mix(gg, 236, glow);
    bb = mix(bb, 217, glow);
    if (md < 78) {
      rr = 241;
      gg = 236;
      bb = 217;
    }
    // Dark ridge at the bottom.
    const ridge = 380 + 30 * Math.sin(x / 38) + 18 * Math.sin(x / 15 + 2);
    if (y > ridge) {
      rr = 10;
      gg = 15;
      bb = 31;
    }
    px[o] = rr;
    px[o + 1] = gg;
    px[o + 2] = bb;
    px[o + 3] = 255;
    void r;
  }
}

const raw = Buffer.alloc((N * 4 + 1) * N);
for (let y = 0; y < N; y++) {
  raw[y * (N * 4 + 1)] = 0;
  px.copy(raw, y * (N * 4 + 1) + 1, y * N * 4, (y + 1) * N * 4);
}
const crcTable = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
const crc = (buf) => {
  let c = 0xffffffff;
  for (const b of buf) c = crcTable[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
};
const chunk = (type, data) => {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type), data]);
  const c = Buffer.alloc(4);
  c.writeUInt32BE(crc(td));
  return Buffer.concat([len, td, c]);
};
const ihdr = Buffer.alloc(13);
ihdr.writeUInt32BE(N, 0);
ihdr.writeUInt32BE(N, 4);
ihdr[8] = 8; // bit depth
ihdr[9] = 6; // RGBA
const png = Buffer.concat([
  Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
  chunk('IHDR', ihdr),
  chunk('IDAT', deflateSync(raw, { level: 9 })),
  chunk('IEND', Buffer.alloc(0)),
]);
const out = path.join(path.dirname(fileURLToPath(import.meta.url)), 'icon.png');
writeFileSync(out, png);
console.log(`wrote ${out} (${png.length} bytes)`);
