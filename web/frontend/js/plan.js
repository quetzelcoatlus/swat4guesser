// The map from above: choosing a map and floor, zooming, dragging and placing the pin.
import { $, button, choose } from './dom.js';
import { data, mapById } from './game_data.js';

let map = null, floor, pin = null;       // pin = { x, y } in world units
let truth = null;                        // the frame, once its answer is shown
let zoom, panX, panY, sheetW, sheetH;
let onPin = () => {};                    // called with true when a pin is placed, false when it is gone

// Plans are drawn with +X up and +Y to the right.
const toSheet = (p) => {
  const [x0, x1, y0, y1] = map.bounds;
  return [(p.y - y0) / (y1 - y0) * sheetW, (x1 - p.x) / (x1 - x0) * sheetH];
};
const toWorld = (sx, sy) => {
  const [x0, x1, y0, y1] = map.bounds;
  return { x: x1 - sy / sheetH * (x1 - x0), y: y0 + sx / sheetW * (y1 - y0) };
};

/* ---- drawing ---- */

function place(el, p) {
  el.hidden = !p;
  if (!p) return;
  const [x, y] = toSheet(p);
  el.style.left = `${x}px`;
  el.style.top = `${y}px`;
  el.style.transform = `scale(${1 / zoom})`;
}

function draw() {
  $('sheet').style.transform = `translate(${panX}px, ${panY}px) scale(${zoom})`;
  const spot = truth?.map === map.id ? truth : null;
  place($('pin'), pin);
  place($('truth'), spot);
  const line = $('line').firstElementChild;
  line.style.display = spot && pin ? '' : 'none';
  if (spot && pin) {
    const [ax, ay] = toSheet(pin), [bx, by] = toSheet(spot);
    for (const [k, v] of Object.entries({ x1: ax, y1: ay, x2: bx, y2: by })) line.setAttribute(k, v);
  }
}

function clampPan() {
  const v = $('view');
  const lim = (pan, size, box) => size <= box ? (box - size) / 2 : Math.min(0, Math.max(box - size, pan));
  panX = lim(panX, sheetW * zoom, v.clientWidth);
  panY = lim(panY, sheetH * zoom, v.clientHeight);
}

function fit() {
  const v = $('view'), f = map.floors[floor];
  const s = Math.min(v.clientWidth / f.w, v.clientHeight / f.h);
  sheetW = f.w * s;
  sheetH = f.h * s;
  $('sheet').style.width = `${sheetW}px`;
  $('sheet').style.height = `${sheetH}px`;
  zoom = 1;
  panX = panY = 0;
  clampPan();
  draw();
}

function zoomAt(mx, my, factor) {
  const z = Math.min(8, Math.max(1, zoom * factor));
  panX = mx - (mx - panX) * z / zoom;
  panY = my - (my - panY) * z / zoom;
  zoom = z;
  clampPan();
  draw();
}

/* ---- maps and floors ---- */

function showFloor(i) {
  floor = i;
  $('planimg').src = `data/maps/${map.id}-${i}.jpg`;
  choose($('floors'), i);
}

function openMap(m) {
  map = m;
  pin = null;
  $('picker').hidden = true;
  $('plan').hidden = false;
  $('planname').textContent = map.title;
  $('floors').replaceChildren(...map.floors.map((_, i) => button(`Level ${i + 1}`, () => showFloor(i))));
  showFloor(map.main ?? 0);
  fit();
  onPin(false);
}

// Back to the list of maps, without a pin.
export function resetPlan() {
  map = pin = truth = null;
  $('plan').hidden = true;
  $('picker').hidden = false;
  onPin(false);
}

export const currentGuess = () => pin && { map, floor, point: pin };

// Shows where the frame was taken, on its own map if the guess was on another one.
export function revealSpot(frame) {
  truth = frame;
  if (!pin || map.id !== frame.map) openMap(mapById.get(frame.map));
  if (floor !== frame.floor) showFloor(frame.floor);
  fit();
}

/* ---- mouse and touch ---- */

function setupInput() {
  const v = $('view');
  const fingers = new Map();   // pointers that are down: id -> [x, y]
  let drag = null;
  const local = (e) => { const r = v.getBoundingClientRect(); return [e.clientX - r.left - v.clientLeft, e.clientY - r.top - v.clientTop]; };
  v.addEventListener('wheel', (e) => { e.preventDefault(); zoomAt(...local(e), e.deltaY < 0 ? 1.25 : 0.8); }, { passive: false });
  // Midpoint of the first two fingers and the distance between them.
  const pinch = () => {
    const [[ax, ay], [bx, by]] = fingers.values();
    return [(ax + bx) / 2, (ay + by) / 2, Math.max(1, Math.hypot(ax - bx, ay - by))];
  };
  v.addEventListener('pointerdown', (e) => {
    fingers.set(e.pointerId, local(e));
    // a gesture that ever had two fingers never places the pin
    drag = { x: e.clientX, y: e.clientY, panX, panY, moved: fingers.size > 1 };
    v.setPointerCapture(e.pointerId);
  });
  v.addEventListener('pointermove', (e) => {
    if (!drag || !fingers.has(e.pointerId)) return;
    if (fingers.size > 1) {
      const [x0, y0, d0] = pinch();
      fingers.set(e.pointerId, local(e));
      const [x1, y1, d1] = pinch();
      panX += x1 - x0;
      panY += y1 - y0;
      zoomAt(x1, y1, d1 / d0);
      return;
    }
    fingers.set(e.pointerId, local(e));
    const dx = e.clientX - drag.x, dy = e.clientY - drag.y;
    if (Math.hypot(dx, dy) > 5) drag.moved = true;
    if (!drag.moved) return;
    panX = drag.panX + dx;
    panY = drag.panY + dy;
    clampPan();
    draw();
  });
  // When one of two fingers is lifted, the other one goes on dragging from where it is.
  const lift = (e) => {
    fingers.delete(e.pointerId);
    drag = null;
    if (!fingers.size) return;
    const [x, y] = fingers.values().next().value, r = v.getBoundingClientRect();
    drag = { x: x + r.left + v.clientLeft, y: y + r.top + v.clientTop, panX, panY, moved: true };
  };
  v.addEventListener('pointerup', (e) => {
    const click = drag && !drag.moved;
    lift(e);
    if (!click || truth) return;
    const [mx, my] = local(e), sx = (mx - panX) / zoom, sy = (my - panY) / zoom;
    if (sx < 0 || sy < 0 || sx > sheetW || sy > sheetH) return;
    pin = toWorld(sx, sy);
    draw();
    onPin(true);
  });
  v.addEventListener('pointercancel', lift);
  window.addEventListener('resize', () => { if (map && !$('plan').hidden) fit(); });
}

export function setupPlan(pinChanged) {
  onPin = pinChanged;
  $('maps').replaceChildren(...data.maps.map((m) => button(m.title, () => openMap(m))));
  $('back').onclick = resetPlan;
  setupInput();
}
