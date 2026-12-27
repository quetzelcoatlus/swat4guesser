// The flow of the game: start page, five frames, summary.
import { showTime, startClock, stopClock } from './clock.js';
import { $, button, choose } from './dom.js';
import { mapById } from './game_data.js';
import { loadBoard, submitScore } from './leaderboard.js';
import { currentGuess, resetPlan, revealSpot, setupPlan } from './plan.js';
import { MAX_SCORE, ROUNDS, TIMES, isRightMap, metresOff, pickRound, score } from './rules.js';
import { store, stored } from './storage.js';

let round, history, frame;
let done;                       // answer revealed for this frame
let seconds;                    // time per frame

const bestKey = () => `s4g-best-${seconds}`;
const total = () => history.reduce((n, h) => n + h.points, 0);

function show(id) {
  for (const s of ['start', 'game', 'summary']) $(s).hidden = s !== id;
}

function status() {
  $('round').textContent = `Frame ${Math.min(history.length + (done ? 0 : 1), ROUNDS)} of ${ROUNDS}`;
  $('total').textContent = `${total()} / ${ROUNDS * MAX_SCORE}`;
}

/* ---- start page ---- */

function chooseTime(t) {
  seconds = t;
  store('s4g-time', t);
  choose($('times'), TIMES.indexOf(t));
  const best = stored(bestKey(), null);
  $('best').textContent = best === null ? '' : `Your best with ${t} s per frame: ${best}`;
  loadBoard($('top'), t);
}

function home() {
  $('round').textContent = $('total').textContent = '';
  chooseTime(seconds);
  show('start');
}

/* ---- a round ---- */

function start() {
  round = pickRound();
  history = [];
  show('game');
  nextFrame();
}

function nextFrame() {
  frame = round[history.length];
  done = false;
  showTime(seconds);
  $('frame').src = `data/frames/${frame.id}.jpg`; // the clock starts when it has loaded
  resetPlan();
  $('result').hidden = true;
  $('back').hidden = $('hint').hidden = false;
  $('submit').textContent = 'Guess';
  status();
  const next = round[history.length + 1];
  if (next) new Image().src = `data/frames/${next.id}.jpg`;
}

// When the time is up the pin counts as it stands; without a pin the frame scores 0.
function reveal(timeUp = false) {
  stopClock();
  const guess = currentGuess(), right = mapById.get(frame.map), hit = isRightMap(frame, guess);
  const points = score(frame, guess), metres = hit ? metresOff(frame, guess) : null;
  history.push({ frame, guessed: guess ? guess.map.title : 'No pin in time', points, metres });
  done = true;
  $('back').hidden = $('hint').hidden = true;
  $('result').hidden = false;
  $('result').innerHTML = '<b></b><div></div>';
  $('result').firstChild.textContent = `${timeUp ? 'Time is up: ' : ''}${points} points`;
  $('result').lastChild.textContent = !guess ? `No pin was placed. It was ${right.title}.` : !hit ? `You picked ${guess.map.title}. It was ${right.title}.`
    : `Right map, about ${metres} m away${guess.floor !== frame.floor ? ', on a different floor' : ''}.`;
  revealSpot(frame);
  $('submit').textContent = history.length < ROUNDS ? 'Next frame' : 'See result';
  $('submit').disabled = timeUp; // a click meant for "Guess" must not skip the result
  if (timeUp) setTimeout(() => { $('submit').disabled = false; }, 800);
  status();
}

/* ---- summary ---- */

function finish() {
  const sum = total(), best = Math.max(sum, stored(bestKey(), 0));
  store(bestKey(), best);
  const box = $('summary');
  box.innerHTML = '<h1></h1><p class="muted"></p><table><tr><th>Frame</th><th>Map</th><th>Your guess</th><th>Points</th></tr></table>'
    + '<form><label>Nickname <input name="name" maxlength="20" required autocomplete="nickname"></label> <button name="send">Add to leaderboard</button><p class="muted" role="status"></p></form>'
    + '<div class="board"></div><button id="again" class="primary">Play again</button> <button id="change">Change time</button>';
  box.querySelector('h1').textContent = `${sum} / ${ROUNDS * MAX_SCORE}`;
  box.querySelector('p').textContent = `Your best with ${seconds} s per frame: ${best}`;
  for (const h of history) {
    const tr = box.querySelector('table').insertRow();
    const img = new Image();
    img.src = `data/frames/${h.frame.id}.jpg`;
    img.alt = '';
    tr.insertCell().append(img);
    tr.insertCell().textContent = mapById.get(h.frame.map).title;
    tr.insertCell().textContent = h.metres === null ? h.guessed : `Right map, ${h.metres} m off`;
    tr.insertCell().textContent = h.points;
  }
  const form = box.querySelector('form'), board = box.querySelector('.board');
  form.elements.name.value = stored('s4g-name', '');
  form.onsubmit = (e) => { e.preventDefault(); submitScore(form, board, seconds, sum); };
  $('again').onclick = start;
  $('change').onclick = home;
  showTime(null);
  loadBoard(board, seconds);
  show('summary');
}

$('play').onclick = start;
$('submit').onclick = () => { if (!done) reveal(); else if (history.length < ROUNDS) nextFrame(); else finish(); };
$('frame').onload = $('frame').onerror = () => { if (!done) startClock(seconds, () => reveal(true)); };
$('times').replaceChildren(...TIMES.map((t) => button(`${t} s`, () => chooseTime(t))));
setupPlan((placed) => { $('submit').disabled = !placed; });
chooseTime(TIMES.includes(stored('s4g-time')) ? stored('s4g-time') : 30);
