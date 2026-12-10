// Мелкие помощники: DOM, даты, задержка ввода.

export const $ = (id) => document.getElementById(id);

// el('button', { class: 'x', onclick: fn }, 'текст', дочерний_узел)
export function el(tag, attrs, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(attrs || {})) {
    if (value === undefined || value === null || value === false) continue;
    if (key === 'class') node.className = value;
    else if (key.startsWith('on') && typeof value === 'function') node.addEventListener(key.slice(2), value);
    else if (key === 'dataset') Object.assign(node.dataset, value);
    else if (value === true) node.setAttribute(key, '');
    else node.setAttribute(key, String(value));
  }
  for (const child of children.flat()) {
    if (child === null || child === undefined || child === false) continue;
    node.append(child instanceof Node ? child : document.createTextNode(String(child)));
  }
  return node;
}

export function clear(node) {
  node.replaceChildren();
  return node;
}

export function debounce(fn, ms) {
  let timer = 0;
  return (...args) => {
    clearTimeout(timer);
    timer = setTimeout(() => fn(...args), ms);
  };
}

const pad = (n) => String(n).padStart(2, '0');

export function todayIso() {
  const d = new Date();
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}`;
}

// Настоящая дата в формате YYYY-MM-DD (30 февраля не пройдёт).
export function isValidDate(text) {
  if (!/^\d{4}-\d{2}-\d{2}$/.test(text)) return false;
  const [y, m, d] = text.split('-').map(Number);
  const date = new Date(Date.UTC(y, m - 1, d));
  return date.getUTCFullYear() === y && date.getUTCMonth() === m - 1 && date.getUTCDate() === d;
}

const MONTHS = ['янв', 'фев', 'мар', 'апр', 'мая', 'июн', 'июл', 'авг', 'сен', 'окт', 'ноя', 'дек'];

// 2026-12-14 -> «14 дек» (с годом, если он не текущий)
export function formatDate(iso) {
  if (!isValidDate(iso)) return iso;
  const [y, m, d] = iso.split('-').map(Number);
  const year = y === new Date().getFullYear() ? '' : ` ${y}`;
  return `${d} ${MONTHS[m - 1]}${year}`;
}

export function isOverdue(task) {
  return !task.status && task.deadline < todayIso();
}

export function formatMicros(us) {
  if (!Number.isFinite(us)) return '';
  if (us < 1000) return `${us} мкс`;
  return `${(us / 1000).toFixed(2).replace('.', ',')} мс`;
}

export function plural(n, one, few, many) {
  const a = Math.abs(n) % 100;
  const b = a % 10;
  if (a > 10 && a < 20) return many;
  if (b > 1 && b < 5) return few;
  if (b === 1) return one;
  return many;
}

// Всплывающее сообщение внизу справа. action = { label, run } добавляет кнопку.
export function toast(text, { error = false, action = null, ms = 5000 } = {}) {
  const box = document.getElementById('toasts');
  const node = el('div', { class: `toast${error ? ' is-error' : ''}` }, el('span', {}, text));
  if (action) {
    node.append(el('button', { type: 'button', onclick: () => { node.remove(); action.run(); } }, action.label));
  }
  box.append(node);
  setTimeout(() => node.remove(), ms);
}
