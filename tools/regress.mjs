// node tools/regress.mjs save|check  - renders a fixed set of shots and compares SHA-1 of the files.
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { findContent, findExe, root } from './paths.mjs';

const store = path.join(root, 'build', 'regress.json');
const exe = findExe(), content = findContent();
const map = (m, ...a) => ['--content', content, '--map', `Maps/${m}.s4m`, ...a];
const cases = {
  hotel_spawn: map('MP-Hotel', '--seed', '3'),
  store_spawn: map('MP-ConvenienceStore', '--seed', '5', '--look-yaw', '40', '--look-pitch', '-5'),
  tenement_spawn: map('SP-Tenement', '--seed', '1', '--width', '960', '--height', '540'),
  dna_editor: map('MP-DNA', '--camera', 'editor', '--seed', '0'),
  garage_overview: map('MP-AutoGarage', '--camera', 'overview', '--overview-yaw', '60', '--overview-pitch', '40'),
  library_pos: map('MP-RedLibrary', '--seed', '2', '--fov', '70', '--exposure', '1.5', '--display', '0.5,0.5,1'),
  mesh: ['--content', content, '--map', 'StaticMeshes/Hotel_sm.usx', '--seed', '2'],
  smoke: ['--smoke', '--seed', '7'],
};
const mode = process.argv[2];
if (!['save', 'check'].includes(mode)) { console.error('usage: node tools/regress.mjs save|check'); process.exit(1); }
const got = {};
for (const [name, args] of Object.entries(cases)) {
  const out = path.join(os.tmpdir(), `s4g_${name}.png`);
  fs.rmSync(out, { force: true });
  try {
    execFileSync(exe, [...args, '--out', out], { stdio: ['ignore', 'pipe', 'pipe'] });
    got[name] = createHash('sha1').update(fs.readFileSync(out)).digest('hex');
  } catch (e) { got[name] = `error: ${String(e.stderr ?? e.message).trim().split('\n').pop()}`; }
}
if (mode === 'save') { fs.writeFileSync(store, JSON.stringify(got, null, 2)); console.log(got); process.exit(0); }
const want = JSON.parse(fs.readFileSync(store, 'utf8'));
let bad = 0;
for (const n of Object.keys(cases)) { const same = got[n] === want[n]; bad += !same; console.log(same ? 'same ' : 'DIFF ', n, same ? '' : `${want[n]} -> ${got[n]}`); }
process.exit(bad ? 1 : 0);
