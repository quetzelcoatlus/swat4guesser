// Shows the online leaderboard and adds scores to it. The server side is web/backend/leaderboard.js.
import { store } from './storage.js';

async function request(time, entry) {
  const r = await fetch(`api/scores?time=${time}`, entry && { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ time, ...entry }) });
  const body = await r.json();
  if (!r.ok) throw new Error(body.error);
  return body;
}

function draw(box, time, scores, mine) {
  box.innerHTML = '<h2></h2><table></table>';
  box.querySelector('h2').textContent = `Leaderboard, ${time} s per frame`;
  if (!scores.length) box.querySelector('table').replaceWith('No scores yet. Be the first.');
  scores.forEach((s, i) => {
    const tr = box.querySelector('table').insertRow();
    tr.classList.toggle('mine', s.name === mine);
    for (const v of [i + 1, s.name, s.points]) tr.insertCell().textContent = v;
  });
}

export async function loadBoard(box, time) {
  box.dataset.time = time;
  box.textContent = '';
  let show;
  try {
    const { scores } = await request(time);
    show = () => draw(box, time, scores);
  } catch {
    show = () => { box.textContent = 'The leaderboard is not available.'; };
  }
  if (box.dataset.time === String(time)) show(); // ignore a late answer for another time, or one after submitting
}

// Sends the nickname in `form` with the points, and shows the new board in `box`.
export async function submitScore(form, box, time, points) {
  const note = form.querySelector('p');
  const name = form.elements.name.value.trim();
  if (!name) return;
  store('s4g-name', name);
  form.elements.send.disabled = true;
  note.textContent = 'Sending...';
  try {
    const r = await request(time, { name, points });
    box.dataset.time = '';
    draw(box, time, r.scores, r.name);
    form.replaceChildren(note);
    note.textContent = r.points > points ? `${r.name} already has a better score: ${r.points}, place ${r.rank}.` : `${r.name} is in place ${r.rank}.`;
  } catch {
    note.textContent = 'The score could not be saved. Try again.';
    form.elements.send.disabled = false;
  }
}
