// Leaderboard for Cloudflare Pages. Bind a D1 database as DB.
// GET  /api/scores?time=30                -> { scores: [{ name, points }] }
// POST /api/scores { name, time, points } -> { name, rank, points, scores }
const TIMES = [15, 30, 60];
const MAX_POINTS = 25000;
const TOP = 20;

let ready;
const setup = (db) => ready ??= db.batch([
  db.prepare('CREATE TABLE IF NOT EXISTS scores (seconds INTEGER NOT NULL, name TEXT NOT NULL COLLATE NOCASE, points INTEGER NOT NULL, at INTEGER NOT NULL, PRIMARY KEY (seconds, name)) WITHOUT ROWID'),
  db.prepare('CREATE INDEX IF NOT EXISTS scores_rank ON scores (seconds, points DESC, at)'),
]).catch((e) => { ready = undefined; throw e; });

const json = (body, status = 200) => Response.json(body, { status, headers: { 'Cache-Control': 'no-store' } });
const top = async (db, time) =>
  (await db.prepare('SELECT name, points FROM scores WHERE seconds = ? ORDER BY points DESC, at LIMIT ?').bind(time, TOP).all()).results;

async function submit(request, db) {
  let body;
  try { body = await request.json(); } catch { return json({ error: 'Bad request' }, 400); }
  const { time, points } = body ?? {};
  const name = typeof body?.name === 'string' ? [...body.name.replace(/[\p{C}\s]+/gu, ' ').trim()].slice(0, 20).join('').trim() : '';
  if (!name) return json({ error: 'Enter a nickname' }, 400);
  if (!TIMES.includes(time) || !Number.isInteger(points) || points < 0 || points > MAX_POINTS) return json({ error: 'Bad request' }, 400);
  await setup(db);
  await db.prepare('INSERT INTO scores (seconds, name, points, at) VALUES (?, ?, ?, ?) ON CONFLICT (seconds, name) DO UPDATE SET name = excluded.name, points = excluded.points, at = excluded.at WHERE excluded.points > scores.points')
    .bind(time, name, points, Date.now()).run();
  const mine = await db.prepare('SELECT name, points, 1 + (SELECT COUNT(*) FROM scores b WHERE b.seconds = a.seconds AND (b.points > a.points OR (b.points = a.points AND b.at < a.at))) AS rank FROM scores a WHERE seconds = ? AND name = ?')
    .bind(time, name).first();
  return json({ ...mine, scores: await top(db, time) });
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname !== '/api/scores') return env.ASSETS.fetch(request);
    if (!env.DB) return json({ error: 'No database connected' }, 503);
    try {
      if (request.method === 'POST') return await submit(request, env.DB);
      if (request.method !== 'GET') return json({ error: 'Method not allowed' }, 405);
      const time = Number(url.searchParams.get('time'));
      if (!TIMES.includes(time)) return json({ error: 'Bad request' }, 400);
      await setup(env.DB);
      return json({ scores: await top(env.DB, time) });
    } catch (e) {
      console.error(e);
      return json({ error: 'Leaderboard error' }, 500);
    }
  },
};
