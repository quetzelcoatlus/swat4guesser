// The countdown in the header.
import { $ } from './dom.js';

const LOW_TIME = 5;
let deadline, ticker;

export function showTime(seconds) {
  $('time').textContent = seconds === null ? '' : `${seconds} s`;
  $('time').classList.toggle('low', seconds !== null && seconds <= LOW_TIME);
}

export function stopClock() {
  clearInterval(ticker);
}

export function startClock(seconds, timeUp) {
  const tick = () => {
    const left = Math.max(0, deadline - performance.now());
    showTime(Math.ceil(left / 1000));
    if (left === 0) timeUp();
  };
  stopClock();
  deadline = performance.now() + seconds * 1000;
  ticker = setInterval(tick, 100);
  tick();
}
