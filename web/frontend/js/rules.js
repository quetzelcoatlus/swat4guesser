// The rules: which frames a round has, and what a guess is worth. Nothing here touches the page.
import { data } from './game_data.js';
import { store, stored } from './storage.js';

export const ROUNDS = 5;
export const MAX_SCORE = 5000;
export const TIMES = [15, 30, 60];    // seconds per frame; web/backend/leaderboard.js has the same list
const UNITS_PER_METRE = 74;           // approximate: a standing player is 136 units tall
const FULL_SCORE_WITHIN = 2 * UNITS_PER_METRE;
const FALLOFF = 0.2;                  // share of the map diagonal at which the score is down to 37%
const HEIGHT_WEIGHT = 3;              // a metre of height counts as three: the wrong floor should hurt

function shuffled(list) {
  const a = [...list];
  for (let i = a.length - 1; i > 0; i--) {
    const j = Math.floor(Math.random() * (i + 1));
    [a[i], a[j]] = [a[j], a[i]];
  }
  return a;
}

// Five different maps, one random frame from each. A frame comes back only after all others of its map were shown.
export function pickRound() {
  const seen = new Set(stored('s4g-seen', []));
  const picked = shuffled(data.maps).slice(0, ROUNDS).map((m) => {
    const all = data.frames.filter((f) => f.map === m.id);
    let left = all.filter((f) => !seen.has(f.id));
    if (!left.length) {
      all.forEach((f) => seen.delete(f.id));
      left = all;
    }
    const f = shuffled(left)[0];
    seen.add(f.id);
    return f;
  });
  store('s4g-seen', [...seen]);
  return picked;
}

// A guess is { map, floor, point }, with the point in world units.
function distance(frame, { map, floor, point }, heightWeight = 1) {
  const dz = floor === frame.floor ? 0 : map.floors[floor].z - frame.z;
  return Math.hypot(point.x - frame.x, point.y - frame.y, dz * heightWeight);
}

export const isRightMap = (frame, guess) => guess !== null && guess.map.id === frame.map;

export const metresOff = (frame, guess) => Math.round(distance(frame, guess) / UNITS_PER_METRE);

// Relative to the size of the map. The 1.5 power keeps near misses cheap and far ones expensive.
export function score(frame, guess) {
  if (!isRightMap(frame, guess)) return 0;
  const [x0, x1, y0, y1] = guess.map.bounds;
  const d = Math.max(0, distance(frame, guess, HEIGHT_WEIGHT) - FULL_SCORE_WITHIN);
  return Math.round(MAX_SCORE * Math.exp(-((d / (FALLOFF * Math.hypot(x1 - x0, y1 - y0))) ** 1.5)));
}
