// node tools/build_game.mjs [--frames 30] [--seed 1] [--jobs 3] [--only Hotel,DNA]
// Renders every map and writes the game's data: web/frontend/data/{manifest.js, frames/, maps/}.
import { spawn } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { findContent, findExe, gameData as out, root } from './paths.mjs';

const arg = (n, d) => { const i = process.argv.indexOf(`--${n}`); return i < 0 ? d : process.argv[i + 1]; };
const frames = Number(arg('frames', 30)), seed = Number(arg('seed', 1)), jobs = Number(arg('jobs', 3));
const only = arg('only', '').toLowerCase().split(',').filter(Boolean);
const exe = findExe(), content = findContent();
const tmp = path.join(root, 'build', 'game');

// One entry per location: the MP versions cover every location. MP-ABomb0 is a copy of MP-ABomb.
const maps = fs.readdirSync(path.join(content, 'Maps')).filter((f) => /^MP-.*\.s4m$/i.test(f) && !/^MP-ABomb0/i.test(f))
  .map((f) => f.replace(/\.s4m$/i, '')).filter((m) => !only.length || only.includes(m.slice(3).toLowerCase()));

const run = (m) => new Promise((done) => {
  const dir = path.join(tmp, m);
  fs.rmSync(dir, { recursive: true, force: true });
  fs.mkdirSync(dir, { recursive: true });
  const t = Date.now();
  const p = spawn(exe, ['--content', content, '--map', `Maps/${m}.s4m`, '--game', dir, '--frames', String(frames), '--seed', String(seed)]);
  let err = '';
  p.stderr.on('data', (d) => { err += d; });
  p.stdout.resume();
  p.on('close', (code) => {
    console.log(`${code === 0 ? 'ok  ' : 'FAIL'} ${m} ${((Date.now() - t) / 1000).toFixed(0)}s${code === 0 ? '' : `\n${err.trim()}`}`);
    done(code === 0);
  });
});

const queue = [...maps], failed = [];
await Promise.all(Array.from({ length: jobs }, async () => { while (queue.length) { const m = queue.shift(); if (!await run(m)) failed.push(m); } }));
if (failed.length) { console.error('failed:', failed.join(', ')); process.exit(1); }

fs.rmSync(out, { recursive: true, force: true });
fs.mkdirSync(path.join(out, 'frames'), { recursive: true });
fs.mkdirSync(path.join(out, 'maps'), { recursive: true });
const manifest = { maps: [], frames: [] };
for (const m of maps) {
  const dir = path.join(tmp, m);
  const j = JSON.parse(fs.readFileSync(path.join(dir, 'map.json'), 'utf8'));
  const id = m.slice(3).toLowerCase();
  manifest.maps.push({
    id, title: j.title, bounds: j.bounds,
    main: j.floors.map((_, i) => j.frames.filter((f) => f.floor === i).length).reduce((b, n, i, a) => (n > a[b] ? i : b), 0),
    floors: j.floors.map((f, i) => {
      fs.copyFileSync(path.join(dir, f.image), path.join(out, 'maps', `${id}-${i}.jpg`));
      return { z: f.z, w: f.w, h: f.h };
    }),
  });
  for (const f of j.frames) {
    // Content hash: the file name must not give the map away.
    const data = fs.readFileSync(path.join(dir, f.image));
    const name = createHash('sha1').update(data).digest('hex').slice(0, 12);
    fs.writeFileSync(path.join(out, 'frames', `${name}.jpg`), data);
    manifest.frames.push({ id: name, map: id, x: f.x, y: f.y, z: f.z, floor: f.floor, yaw: f.yaw });
  }
}
manifest.maps.sort((a, b) => a.title.localeCompare(b.title));
manifest.frames.sort((a, b) => a.id.localeCompare(b.id));
if (new Set(manifest.frames.map((f) => f.id)).size !== manifest.frames.length) { console.error('duplicate frames'); process.exit(1); }
// A script instead of JSON, so the page has it before the game starts.
fs.writeFileSync(path.join(out, 'manifest.js'), `window.S4G_DATA = ${JSON.stringify(manifest)};\n`);
const files = fs.readdirSync(out, { recursive: true, withFileTypes: true }).filter((f) => f.isFile());
const size = files.reduce((n, f) => n + fs.statSync(path.join(f.parentPath, f.name)).size, 0);
console.log(`${manifest.maps.length} maps, ${manifest.frames.length} frames, ${files.length} files, ${(size / 1048576).toFixed(1)} MB in web/frontend/data`);
