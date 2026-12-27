// node tools/gallery.mjs [count-per-map] [map.s4m ...]
// Renders evenly spread spawns plus the designers' editor cameras into renders/gallery with an index.html.
// Exits non-zero if a render fails or two frames are identical.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { spawnSync } from 'node:child_process';
import { findContent, findExe, root } from './paths.mjs';

const exe = findExe(), content = findContent();
const out = path.join(root, 'renders', 'gallery');
const count = +(process.argv[2] ?? 8);
const maps = process.argv.length > 3 ? process.argv.slice(3) : ['MP-Hotel.s4m', 'MP-ConvenienceStore.s4m'];
fs.mkdirSync(out, { recursive: true });
for (const f of fs.readdirSync(out)) if (f.endsWith('.png')) fs.unlinkSync(path.join(out, f));
const hashes = new Map(); let bad = 0; const shots = [];
const shot = (map, camera, seed) => {
  const name = `${map.replace(/\.s4m$/i, '').toLowerCase()}-${camera}${String(seed).padStart(3, '0')}.png`;
  const file = path.join(out, name);
  const r = spawnSync(exe, ['--content', content, '--map', map, '--camera', camera, '--seed', String(seed), '--out', file], { encoding: 'utf8' });
  if (r.status !== 0) { console.error('FAILED', name, r.stderr); bad++; return 0; }
  const h = crypto.createHash('md5').update(fs.readFileSync(file)).digest('hex');
  if (hashes.has(h)) { console.error('DUPLICATE', name, 'same as', hashes.get(h)); bad++; } else hashes.set(h, name);
  const info = r.stdout.split('\n')[0].replace(/^.* from /, '');
  shots.push({ map, name, info }); console.log(name, '-', info);
  return +(/views (\d+)/.exec(r.stdout)?.[1] ?? 0);
};
for (const m of maps) {
  const views = shot(m, 'spawn', 0);
  const spawns = Math.max(1, views - 2);
  for (let i = 1; i < count; i++) shot(m, 'spawn', Math.floor((i * spawns) / count));
  shot(m, 'editor', 0);
}
fs.writeFileSync(path.join(out, 'index.html'), `<!doctype html><meta charset="utf-8"><title>s4g gallery</title><style>body{background:#111;color:#ccc;font:14px system-ui;margin:24px}h2{font-weight:500}div{display:grid;grid-template-columns:repeat(auto-fill,minmax(420px,1fr));gap:16px}figure{margin:0}img{width:100%;display:block}figcaption{padding:6px 0}</style>` +
  maps.map((m) => `<h2>${m}</h2><div>` + shots.filter((s) => s.map === m).map((s) => `<figure><a href="${s.name}"><img loading="lazy" src="${s.name}"></a><figcaption>${s.info}</figcaption></figure>`).join('') + '</div>').join(''));
console.log(`${shots.length} frames, ${hashes.size} unique, ${bad} problems`);
process.exit(bad ? 1 : 0);
