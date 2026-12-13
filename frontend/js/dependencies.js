// Связи между задачами, рекомендованный порядок и порядок для выбранных задач.
import * as api from './api.js';
import { state } from './state.js';
import { $, el, clear, formatDate, toast } from './utils.js';

const MAX_PICK = 5;
let selected = new Set();

const nameOf = (id) => {
  const task = state.all.find((t) => t.id === id);
  return task ? task.name : `задача №${id}`;
};

function showError(text) {
  const box = $('dep-error');
  box.hidden = !text;
  box.textContent = text;
}

function taskLine(task) {
  return el('li', {},
    el('span', { class: `prio p${task.priority}`, title: `Приоритет ${task.priority}` }, String(task.priority)),
    el('span', { class: 'name' }, task.name),
    el('span', { class: 'deadline' }, formatDate(task.deadline)));
}

function fillSelect(select, keep) {
  clear(select);
  for (const task of state.all) select.append(el('option', { value: String(task.id) }, task.name));
  if (keep && state.all.some((t) => String(t.id) === keep)) select.value = keep;
}

function renderLinks(links) {
  const list = clear($('dep-list'));
  if (links.length === 0) {
    list.append(el('li', {}, el('span', { class: 'side-note' }, 'Связей пока нет. Свяжите две задачи, если одну нельзя начать без другой.')));
    return;
  }
  for (const link of links) {
    const remove = el('button', { type: 'button', class: 'link-btn danger', onclick: async () => {
      try {
        await api.dependencies.remove(link.taskId, link.dependsOn);
        await renderDeps();
      } catch (error) {
        if (error.status !== 401) toast(error.message, { error: true });
      }
    } }, 'Убрать');
    list.append(el('li', {},
      el('span', { class: 'dep-text' }, el('b', {}, nameOf(link.taskId)), el('span', { class: 'dep-arrow' }, ' после '), el('b', {}, nameOf(link.dependsOn))),
      remove));
  }
}

function renderPick(tasks) {
  const list = clear($('pick-list'));
  const open = tasks.filter((t) => !t.status);
  selected = new Set([...selected].filter((id) => open.some((t) => t.id === id)));
  if (open.length === 0) {
    list.append(el('li', {}, el('p', { class: 'side-note', style: 'padding:.7rem .8rem' }, 'Нет невыполненных задач.')));
  }
  for (const task of open) {
    const box = el('input', { type: 'checkbox', onchange: (event) => {
      if (event.target.checked) selected.add(task.id); else selected.delete(task.id);
      syncPick();
    } });
    box.checked = selected.has(task.id);
    box.dataset.id = String(task.id);
    list.append(el('li', {}, el('label', {}, box,
      el('span', { class: `prio p${task.priority}` }, String(task.priority)),
      el('span', { class: 'name' }, task.name))));
  }
  syncPick();
}

function syncPick() {
  const full = selected.size >= MAX_PICK;
  for (const box of $('pick-list').querySelectorAll('input')) box.disabled = full && !box.checked;
  $('pick-run').disabled = selected.size === 0;
  $('pick-count').textContent = selected.size
    ? `Выбрано ${selected.size} из ${MAX_PICK}`
    : '';
}

export async function renderDeps() {
  // Списки выбора заполняем даже если запросы ниже не удались.
  fillSelect($('dep-task'), $('dep-task').value);
  renderDependencyOptions();
  renderPick(state.all);

  try {
    const [links, recommended] = await Promise.all([api.dependencies.list(), api.tasks.recommendations()]);
    renderLinks(links);
    const order = clear($('rec-list'));
    if (recommended.length === 0) {
      order.append(el('li', {}, el('span', { class: 'side-note' }, 'Все задачи выполнены или список пуст.')));
    }
    for (const task of recommended) order.append(taskLine(task));
  } catch (error) {
    if (error.status !== 401) toast(error.message, { error: true });
  }
}

function renderDependencyOptions() {
  const list = $('dep-options');
  const keep = new Set([...list.querySelectorAll('input:checked')].map(input => input.value));
  list.replaceChildren();
  for (const task of state.all) {
    if (String(task.id) === $('dep-task').value) continue;
    const box = el('input', { type: 'checkbox', value: String(task.id) });
    box.checked = keep.has(box.value);
    list.append(el('li', {}, el('label', {}, box, el('span', { class: 'name' }, task.name))));
  }
  if (!list.children.length) list.append(el('li', {}, 'Нужно хотя бы две задачи.'));
}

export function initDependencies() {
  $('dep-task').addEventListener('change', renderDependencyOptions);
  $('dep-form').addEventListener('submit', async event => {
    event.preventDefault();
    showError('');
    const anchor = Number($('dep-task').value);
    const before = document.querySelector('input[name="dep-direction"]:checked').value === 'before';
    const ids = [...$('dep-options').querySelectorAll('input:checked')].map(input => Number(input.value));
    if (!anchor || !ids.length) return showError('Выбери опорную и хотя бы одну связанную задачу.');
    const edges = ids.map(id => before ? { taskId: anchor, dependsOn: id } : { taskId: id, dependsOn: anchor });
    const save = $('dep-save');
    save.disabled = true;
    try {
      const { added } = await api.dependencies.addBatch(edges);
      for (const box of $('dep-options').querySelectorAll('input')) box.checked = false;
      toast(added ? `Добавлено связей: ${added}` : 'Эти связи уже существуют.');
      await renderDeps();
    } catch (error) {
      if (error.status !== 401) showError(error.code === 'DEPENDENCY_CYCLE' ? 'Возникнет цикл. Ни одна новая связь не сохранена.' : error.message);
    } finally { save.disabled = false; }
  });

  $('pick-run').addEventListener('click', async () => {
    const result = clear($('pick-result'));
    try {
      const ordered = await api.tasks.order([...selected]);
      for (const task of ordered) result.append(taskLine(task));
      if (ordered.length === 0) result.append(el('li', {}, el('span', { class: 'side-note' }, 'Выбранные задачи уже выполнены.')));
    } catch (error) {
      if (error.status !== 401) toast(error.message, { error: true });
    }
  });
}
