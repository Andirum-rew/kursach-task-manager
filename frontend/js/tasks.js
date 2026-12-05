'use strict';
const taskForm = $('task-form');
const taskDialog = $('task-dialog');
let editing = null;
let editorTags = [];
let saving = false;
for (const select of document.querySelectorAll('[data-priorities]')) {
  for (let i = 1; i <= 5; i++) {
    const option = element('option', i === 1 ? '1 — высший' : String(i));
    option.value = i;
    select.append(option);
  }
}
function renderEditorTags() {
  $('editor-tags').replaceChildren(...editorTags.map(tag => tagChip(tag, () => {
    editorTags = editorTags.filter(value => value !== tag);
    renderEditorTags();
    $('tag-input').focus();
  }, ' ×', null)));
}
function commitTag() {
  const input = $('tag-input');
  const tag = input.value.trim();
  if (!tag) return;
  if (editorTags.includes(tag)) throw new Error('Этот тег уже добавлен.');
  editorTags.push(tag);
  input.value = '';
  renderEditorTags();
}
function openTask(task) {
  editing = task || null;
  taskForm.reset();
  taskForm.elements.namedItem('name').value = task?.name ?? '';
  taskForm.elements.priority.value = task?.priority ?? 3;
  taskForm.elements.deadline.value = task?.deadline ?? today();
  editorTags = [...(task?.tags || [])];
  $('dialog-title').textContent = task ? 'Изменить задачу' : 'Новая задача';
  message($('form-error'));
  renderEditorTags();
  taskDialog.showModal();
}
$('add-task').addEventListener('click', () => openTask());
$('cancel-task').addEventListener('click', () => taskDialog.close());
taskDialog.addEventListener('cancel', event => { if (saving) event.preventDefault(); });
$('tag-input').addEventListener('keydown', event => {
  if (event.key !== 'Enter' || event.isComposing) return;
  event.preventDefault();
  try { commitTag(); message($('form-error')); } catch (error) { message($('form-error'), error.message, true); }
});
taskForm.addEventListener('submit', event => {
  event.preventDefault();
  if (saving) return;
  busy($('save-task'), async () => {
    const values = new FormData(taskForm);
    const name = values.get('name').trim();
    const priority = Number(values.get('priority'));
    const deadline = values.get('deadline');
    if (!name) throw new Error('Введите название задачи.');
    if (!Number.isInteger(priority) || priority < 1 || priority > 5) throw new Error('Укажите приоритет от 1 до 5.');
    if (!validDate(deadline)) throw new Error('Укажите существующую дату.');
    commitTag();
    saving = true;
    $('cancel-task').disabled = true;
    try {
      const task = { name, priority, deadline, tags: [...editorTags], status: editing?.status ?? false };
      if (editing) await taskApi.update(editing.id, task); else await taskApi.create(task);
      taskDialog.close();
      await refreshAll();
    } finally { saving = false; $('cancel-task').disabled = false; }
  }, text => message($('form-error'), text, true));
});
function renderTasks(tasks) {
  const list = $('tasks-list');
  $('tasks-count').textContent = `Показано: ${tasks.length}`;
  if (!tasks.length) {
    list.replaceChildren(element('p', allTasks.length ? 'Нет задач по выбранным условиям.' : 'Пока нет задач. Добавьте первую!', 'empty'));
    return;
  }
  list.replaceChildren(...tasks.map(task => {
    const card = element('article', null, task.status ? 'task done' : 'task');
    const main = element('div');
    const details = element('div', null, 'chips');
    const late = !task.status && task.deadline < today();
    const date = element('time', late ? `Просрочено · ${task.deadline}` : task.deadline, late ? 'badge late' : 'badge');
    date.dateTime = task.deadline;
    details.append(element('span', `Приоритет ${task.priority}`, `badge priority-${task.priority}`), date);
    main.append(element('h3', task.name), details);
    const tags = task.tags || [];
    if (tags.length) {
      const row = element('div', null, 'chips tags');
      row.append(...tags.map(tag => tagChip(tag, () => toggleTag(tag))));
      main.append(row);
    }
    const check = element('input');
    check.type = 'checkbox';
    check.checked = task.status;
    check.addEventListener('change', () => busy(check, async () => {
      const { id, name, priority, deadline, tags } = task;
      if (check.checked && taskApi.complete) await taskApi.complete(id);
      else await taskApi.update(id, { name, priority, deadline, tags: tags || [], status: check.checked });
      await refreshAll();
    }, text => { check.checked = task.status; showError(text); }));
    const label = element('label');
    const category = tags.find(tag => Object.hasOwn(categories, tag));
    label.append(check, category ? categories[category].done : 'Выполнено');
    const actions = element('div', null, 'actions');
    const remove = button('Удалить', () => {
      if (!confirm(`Удалить задачу «${task.name}»?`)) return;
      busy(remove, async () => { await taskApi.remove(task.id); await refreshAll(); }, showError);
    }, 'danger');
    actions.append(label, button('Изменить', () => openTask(task)), remove);
    card.append(main, actions);
    return card;
  }));
}
