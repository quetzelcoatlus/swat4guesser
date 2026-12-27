// Helpers for the page.
export const $ = (id) => document.getElementById(id);

export function button(text, onclick) {
  const b = document.createElement('button');
  b.textContent = text;
  b.onclick = onclick;
  return b;
}

// Marks one button of a row as the chosen one.
export function choose(row, index) {
  [...row.children].forEach((b, i) => { b.classList.toggle('on', i === index); b.setAttribute('aria-pressed', i === index); });
}
