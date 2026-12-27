// node tools/pack_zip.mjs  -> build/s4g-game.zip for Cloudflare Pages drag and drop.
// Puts the frontend and the backend together, with the file names Cloudflare Pages expects.
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { backend, frontend, gameData, root } from './paths.mjs';

if (!fs.existsSync(path.join(gameData, 'manifest.js'))) { console.error('No game data yet. Run: node tools/build_game.mjs'); process.exit(1); }

const files = fs.readdirSync(frontend, { recursive: true, withFileTypes: true }).filter((f) => f.isFile())
  .map((f) => path.join(f.parentPath, f.name)).map((f) => [path.relative(frontend, f).split(path.sep).join('/'), f]);
files.push(['_worker.js', path.join(backend, 'leaderboard.js')], ['_routes.json', path.join(backend, 'routes.json')]);

const DATE_1980 = 0x21; // a fixed date, so the same files always give the same zip
const local = [], central = [];
let offset = 0;
for (const [name, file] of files) {
  const data = fs.readFileSync(file), nameBytes = Buffer.from(name);
  const packed = zlib.deflateRawSync(data), stored = packed.length >= data.length;
  const body = stored ? data : packed;
  // The fields both headers share: version, flags, method, time, date, CRC, sizes, name length, extra length.
  const common = Buffer.alloc(26);
  common.writeUInt16LE(20, 0);
  common.writeUInt16LE(stored ? 0 : 8, 4);
  common.writeUInt16LE(DATE_1980, 8);
  common.writeUInt32LE(zlib.crc32(data), 10);
  common.writeUInt32LE(body.length, 14);
  common.writeUInt32LE(data.length, 18);
  common.writeUInt16LE(nameBytes.length, 22);
  local.push(Buffer.from('PK\x03\x04', 'latin1'), common, nameBytes, body);
  const tail = Buffer.alloc(14);
  tail.writeUInt32LE(offset, 10);
  central.push(Buffer.from('PK\x01\x02\x14\x00', 'latin1'), common, tail, nameBytes);
  offset += 30 + nameBytes.length + body.length;
}
const directory = Buffer.concat(central), end = Buffer.alloc(22);
end.write('PK\x05\x06', 'latin1');
end.writeUInt16LE(files.length, 8);
end.writeUInt16LE(files.length, 10);
end.writeUInt32LE(directory.length, 12);
end.writeUInt32LE(offset, 16);

const zip = path.join(root, 'build', 's4g-game.zip');
fs.mkdirSync(path.dirname(zip), { recursive: true });
fs.writeFileSync(zip, Buffer.concat([...local, directory, end]));
console.log(`${zip}: ${files.length} files, ${(fs.statSync(zip).size / 1048576).toFixed(1)} MB`);
