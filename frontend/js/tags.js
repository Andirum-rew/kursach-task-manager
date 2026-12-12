// Теги: быстрые категории библиотеки, облако тегов, цвета чипов, подписи статуса.
import { LIBRARY, DEFAULT_DONE_LABEL } from './config.js';
import { state, refresh } from './state.js';
import { $, el, clear } from './utils.js';

export function libraryEntry(tag) {
  return LIBRARY.find((item) => item.tag === tag);
}

// Подпись чекбокса: «прочитано» для Книг, «просмотрено» для Фильмов и так далее.
export function doneLabel(task) {
  for (const tag of task.tags || []) {
    const entry = libraryEntry(tag);
    if (entry) return entry.done;
  }
  return DEFAULT_DONE_LABEL;
}

// Чип тега. Если передан onClick, это кнопка-фильтр.
export function chip(tag, { onClick = null, pressed = false, extra = '' } = {}) {
  const entry = libraryEntry(tag);
  const attrs = { class: `chip${entry ? '' : ' chip--neutral'}` };
  if (entry) attrs.style = `--h:${entry.hue}`;
  const content = [tag, extra ? el('span', { class: 'count' }, extra) : null];
  if (!onClick) return el('span', attrs, content);
  return el('button', { ...attrs, type: 'button', 'aria-pressed': String(pressed), onclick: onClick }, content);
}

export function toggleTag(tag) {
  const tags = state.filters.tags;
  const i = tags.indexOf(tag);
  if (i >= 0) tags.splice(i, 1); else tags.push(tag);
  refresh();
}

export function setSingleTag(tag) {
  state.filters.tags = tag ? [tag] : [];
  refresh();
}

function tagCounts() {
  const counts = new Map();
  for (const task of state.all) {
    for (const tag of task.tags || []) counts.set(tag, (counts.get(tag) || 0) + 1);
  }
  return [...counts.entries()].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0], 'ru'));
}

export function renderTags() {
  const selected = state.filters.tags;

  const shelf = clear($('library-tabs'));
  const tabs = [{ tag: '', label: 'Все' }, ...LIBRARY.map((item) => ({ tag: item.tag, label: item.tag }))];
  for (const tab of tabs) {
    const pressed = tab.tag === '' ? selected.length === 0 : selected.length === 1 && selected[0] === tab.tag;
    const entry = libraryEntry(tab.tag);
    shelf.append(el('button', {
      type: 'button', 'aria-pressed': String(pressed), onclick: () => setSingleTag(tab.tag),
    }, entry ? el('span', { class: 'dot', style: `--h:${entry.hue}` }) : null, tab.label));
  }

  const cloud = clear($('tag-cloud'));
  const counts = tagCounts();
  for (const [tag, count] of counts) {
    cloud.append(chip(tag, { onClick: () => toggleTag(tag), pressed: selected.includes(tag), extra: String(count) }));
  }
  // Выбранные теги, у которых не осталось задач, всё равно можно снять.
  for (const tag of selected) {
    if (!counts.some(([t]) => t === tag)) cloud.append(chip(tag, { onClick: () => toggleTag(tag), pressed: true, extra: '0' }));
  }
  $('tag-hint').textContent = counts.length
    ? 'Нажмите на тег, чтобы показать только такие задачи. Нажмите ещё раз, чтобы снять.'
    : 'Добавьте теги в форме задачи, чтобы фильтровать список.';

  const match = $('tag-match');
  match.hidden = selected.length < 2;
  for (const button of match.querySelectorAll('button')) {
    button.setAttribute('aria-pressed', String(button.dataset.match === state.filters.tagMatch));
  }
}

export function initTags() {
  $('tag-match').addEventListener('click', (event) => {
    const button = event.target.closest('button[data-match]');
    if (!button) return;
    state.filters.tagMatch = button.dataset.match;
    refresh();
  });
}

// Подсказки для ввода тегов в форме.
export function fillTagSuggestions(selected, addTag) {
  const list = clear($('tag-suggest'));
  const known = new Set([...LIBRARY.map((item) => item.tag), ...tagCounts().map(([tag]) => tag)]);
  const existing = new Set(selected.map((tag) => tag.toLowerCase()));
  for (const tag of known) {
    if (!existing.has(tag.toLowerCase())) list.append(chip(tag, { onClick: () => addTag(tag) }));
  }
}
