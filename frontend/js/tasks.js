// Список задач, форма добавления и изменения, «выполнено», удаление.
import * as api from './api.js';
import { state, refresh, switchView } from './state.js';
import { chip, doneLabel, toggleTag, fillTagSuggestions } from './tags.js';
import { buildQuery, hasActiveFilters, resetFilters, validateFilters } from './filters.js';
import { $, el, clear, formatDate, formatMicros, isOverdue, isValidDate, todayIso, toast } from './utils.js';

let loadToken = 0;

// ---------- список ----------

export async function loadVisible() {
  const list = $('task-list');
  const problem = validateFilters();
  const errorBox = $('filter-error');
  errorBox.hidden = !problem;
  errorBox.textContent = problem;
  if (problem) return;

  const token = ++loadToken;
  list.setAttribute('aria-busy', 'true');
  try {
    const { data, elapsed } = await api.tasks.list(buildQuery());
    if (token !== loadToken) return;
    renderList(data, elapsed);
  } catch (error) {
    if (token !== loadToken) return;
    if (error.status === 401) return;
    clear(list).append(el('li', { class: 'empty' },
      el('p', {}, error.message),
      el('button', { type: 'button', class: 'btn', onclick: () => refresh() }, 'Повторить')));
    $('tasks-info').textContent = '';
  } finally {
    if (token === loadToken) list.setAttribute('aria-busy', 'false');
  }
}

function renderList(tasks, elapsed) {
  const list = clear($('task-list'));
  const total = state.all.length;
  const info = $('tasks-info');
  const time = Number.isFinite(elapsed) ? ` · сервер потратил ${formatMicros(elapsed)}` : '';
  info.textContent = total
    ? `Показано ${tasks.length} из ${total}${time}`
    : '';

  $('reset-filters').hidden = !hasActiveFilters();

  if (tasks.length === 0) {
    list.append(emptyState(total === 0));
    return;
  }
  for (const task of tasks) list.append(taskRow(task));
}

function emptyState(noTasksAtAll) {
  if (noTasksAtAll) {
    return el('li', { class: 'empty' },
      el('p', {}, 'Задач пока нет. Добавьте первую или загрузите список из файла.'),
      el('button', { type: 'button', class: 'btn btn-primary', onclick: () => openDialog() }, 'Добавить задачу'));
  }
  return el('li', { class: 'empty' },
    el('p', {}, 'Под эти фильтры ничего не подошло.'),
    el('button', { type: 'button', class: 'btn', onclick: resetFilters }, 'Сбросить фильтры'));
}

function taskRow(task) {
  const late = isOverdue(task);
  const label = doneLabel(task);

  const checkbox = el('input', {
    type: 'checkbox', checked: task.status,
    'aria-label': `${label}: ${task.name}`,
    onchange: (event) => setDone(task, event.target.checked, event.target),
  });
  checkbox.checked = task.status;

  const meta = el('div', { class: 'task-meta' },
    el('span', { class: `prio p${task.priority}`, title: `Приоритет ${task.priority}` }, String(task.priority)),
    el('span', { class: `deadline${late ? ' is-late' : ''}` }, `${late ? 'просрочено, ' : 'до '}${formatDate(task.deadline)}`),
    ...(task.tags || []).map((tag) => chip(tag, { onClick: () => toggleTag(tag), pressed: state.filters.tags.includes(tag) })),
    task.status ? el('span', { class: 'task-done-label' }, label) : null);

  const del = el('button', { type: 'button', class: 'link-btn danger' }, 'Удалить');
  armDelete(del, task);

  return el('li', { class: `task${task.status ? ' is-done' : ''}` },
    el('div', { class: 'task-check' }, checkbox),
    el('div', {}, el('p', { class: 'task-name' }, task.name), meta),
    el('div', { class: 'task-actions' },
      el('button', { type: 'button', class: 'link-btn', onclick: () => openDialog(task) }, 'Изменить'), del));
}

async function setDone(task, done, checkbox) {
  checkbox.disabled = true;
  try {
    if (done) {
      await api.tasks.complete(task.id);
    } else {
      // Для снятия отметки отдельного маршрута нет: сохраняем задачу целиком с status=false.
      await api.tasks.update(task.id, { name: task.name, priority: task.priority, status: false, deadline: task.deadline, tags: task.tags });
    }
  } catch (error) {
    if (error.status !== 401) toast(error.message, { error: true });
  }
  refresh();
}

// Удаление в два нажатия: первое просит подтверждения, второе удаляет.
function armDelete(button, task) {
  let timer = 0;
  button.addEventListener('click', async () => {
    if (!button.dataset.armed) {
      button.dataset.armed = '1';
      button.textContent = 'Точно удалить?';
      timer = setTimeout(() => { delete button.dataset.armed; button.textContent = 'Удалить'; }, 4000);
      return;
    }
    clearTimeout(timer);
    button.disabled = true;
    try {
      await api.tasks.remove(task.id);
      toast(`Задача «${task.name}» удалена.`);
    } catch (error) {
      if (error.code === 'HAS_DEPENDENCIES') {
        toast(error.message, { error: true, action: { label: 'Открыть связи', run: () => switchView('deps') }, ms: 8000 });
      } else if (error.status !== 401) {
        toast(error.message, { error: true });
      }
    }
    refresh();
  });
}

// ---------- форма ----------

let editing = null;   // редактируемая задача или null
let formTags = [];

const dialog = () => $('task-dialog');

function showFieldError(id, text) {
  const node = $(id);
  node.hidden = !text;
  node.textContent = text || '';
}

function renderChips() {
  const box = $('t-chips');
  for (const old of [...box.querySelectorAll('.chip')]) old.remove();
  const input = $('t-tag-input');
  formTags.forEach((tag, index) => {
    const node = chip(tag);
    node.append(el('button', { type: 'button', 'aria-label': `Убрать тег ${tag}`, onclick: () => { formTags.splice(index, 1); renderChips(); input.focus(); } }, '×'));
    box.insertBefore(node, input);
  });
  fillTagSuggestions(formTags, (tag) => {
    formTags.push(tag);
    showFieldError('t-tags-err', '');
    renderChips();
    input.focus();
  });
}

// Добавляет введённый текст как тег. Возвращает false, если он не подошёл.
function commitTag() {
  const input = $('t-tag-input');
  const text = input.value.trim();
  if (!text) return true;
  if (formTags.some((tag) => tag.toLowerCase() === text.toLowerCase())) {
    showFieldError('t-tags-err', `Тег «${text}» уже добавлен.`);
    return false;
  }
  formTags.push(text);
  input.value = '';
  showFieldError('t-tags-err', '');
  renderChips();
  return true;
}

export function openDialog(task = null) {
  editing = task;
  formTags = task ? [...(task.tags || [])] : [];
  $('dialog-title').textContent = task ? 'Изменить задачу' : 'Новая задача';
  $('t-save').textContent = task ? 'Сохранить' : 'Добавить';
  $('t-name').value = task ? task.name : '';
  $('t-priority').value = String(task ? task.priority : 3);
  $('t-deadline').value = task ? task.deadline : todayIso();
  $('t-tag-input').value = '';
  for (const id of ['t-name-err', 't-deadline-err', 't-tags-err']) showFieldError(id, '');
  $('t-error').hidden = true;
  renderChips();
  dialog().showModal();
  $('t-name').focus();
}

async function submitForm(event) {
  event.preventDefault();
  if (!commitTag()) return;

  const name = $('t-name').value.trim();
  const deadline = $('t-deadline').value;
  let ok = true;

  showFieldError('t-name-err', name ? '' : 'Введите название задачи.');
  if (!name) ok = false;
  let deadlineProblem = '';
  if (!deadline) deadlineProblem = 'Укажите срок.';
  else if (!isValidDate(deadline)) deadlineProblem = 'Такой даты не существует.';
  showFieldError('t-deadline-err', deadlineProblem);
  if (deadlineProblem) ok = false;
  if (!ok) return;

  const body = {
    name,
    priority: Number($('t-priority').value),
    status: editing ? editing.status : false,
    deadline,
    tags: formTags,
  };

  const save = $('t-save');
  save.disabled = true;
  try {
    if (editing) await api.tasks.update(editing.id, body);
    else await api.tasks.create(body);
    dialog().close();
    toast(editing ? 'Изменения сохранены.' : 'Задача добавлена.');
    refresh();
  } catch (error) {
    if (error.status === 401) { dialog().close(); return; }
    const box = $('t-error');
    box.textContent = error.message;
    box.hidden = false;
  } finally {
    save.disabled = false;
  }
}

export function initTasks() {
  $('open-add').addEventListener('click', () => openDialog());
  $('t-cancel').addEventListener('click', () => dialog().close());
  $('task-form').addEventListener('submit', submitForm);
  $('t-tag-input').addEventListener('keydown', (event) => {
    if (event.key === 'Enter' || event.key === ',') {
      event.preventDefault();
      commitTag();
    } else if (event.key === 'Backspace' && !event.target.value && formTags.length) {
      formTags.pop();
      renderChips();
    }
  });
  // Выбор подсказки из списка добавляет тег сразу.
  $('t-tag-input').addEventListener('input', (event) => {
    if (event.inputType === 'insertReplacementText') commitTag();
  });
  // Клик по затемнению закрывает окно.
  dialog().addEventListener('mousedown', (event) => { if (event.target === dialog()) dialog().close(); });
}

