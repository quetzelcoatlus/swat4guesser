// node tools/serve.mjs [port]  - the web game on http://localhost:8080, with the leaderboard.
// Runs web/backend/leaderboard.js the way Cloudflare Pages would, with the scores in build/leaderboard-<port>.db.
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { DatabaseSync } from 'node:sqlite';
import leaderboard from '../web/backend/leaderboard.js';
import { frontend, gameData, root } from './paths.mjs';

const port = Number(process.argv[2] ?? 8080);
const types = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.jpg': 'image/jpeg' };

// The few D1 calls the leaderboard uses, on top of Node's SQLite.
function openD1(file) {
  const db = new DatabaseSync(file);
  const statement = (sql, args = []) => ({
    bind: (...a) => statement(sql, a),
    all: async () => ({ results: db.prepare(sql).all(...args) }),
    first: async () => db.prepare(sql).get(...args) ?? null,
    run: async () => db.prepare(sql).run(...args),
  });
  return { prepare: (sql) => statement(sql), batch: async (list) => { for (const s of list) await s.run(); } };
}

if (!fs.existsSync(path.join(gameData, 'manifest.js'))) console.error('No game data yet. Run: node tools/build_game.mjs');
fs.mkdirSync(path.join(root, 'build'), { recursive: true });
const env = { DB: openD1(path.join(root, 'build', `leaderboard-${port}.db`)) };

async function api(req, res) {
  const chunks = [];
  for await (const c of req) chunks.push(c);
  const body = chunks.length ? Buffer.concat(chunks) : undefined;
  const r = await leaderboard.fetch(new Request(`http://localhost:${port}${req.url}`, { method: req.method, body }), env);
  res.writeHead(r.status, Object.fromEntries(r.headers)).end(Buffer.from(await r.arrayBuffer()));
}

http.createServer((req, res) => {
  let rel;
  try { rel = decodeURIComponent(new URL(req.url, 'http://localhost').pathname); } catch { res.writeHead(400).end(); return; }
  if (rel === '/api/scores') { api(req, res).catch((e) => { console.error(e); res.writeHead(500).end(); }); return; }
  const file = path.join(frontend, rel.endsWith('/') ? `${rel}index.html` : rel);
  if (!file.startsWith(frontend + path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) { res.writeHead(404).end('Not found'); return; }
  res.writeHead(200, { 'Content-Type': types[path.extname(file)] ?? 'application/octet-stream', 'Cache-Control': 'no-cache' });
  fs.createReadStream(file).pipe(res);
}).on('error', (e) => { console.error(e.message); process.exit(1); }).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
