// app.js — запуск приложения и общая логика (навигация, тема, связывание модулей).
window.TM = window.TM || {};

TM.util = (function () {
  function plural(n) {
    const m10 = n % 10, m100 = n % 100;
    if (m10 === 1 && m100 !== 11) return 'задача';
    if (m10 >= 2 && m10 <= 4 && (m100 < 12 || m100 > 14)) return 'задачи';
    return 'задач';
  }
  return { plural: plural };
})();

(function () {
  const state = {
    tasks: [],
    view: 'tasks',
    filters: { search: '', status: 'all', priority: 'all', sort: 'deadline-asc' },
    editingId: null,
    returnFocus: null
  };

  function $(s, r) { return (r || document).querySelector(s); }
  function $$(s, r) { return Array.prototype.slice.call((r || document).querySelectorAll(s)); }

  const views = { tasks: $('#view-tasks'), stats: $('#view-stats') };
  const navItems = $$('.nav-item');
  const themeToggles = $$('.theme-toggle');

  const tasksList = $('#tasks-list');
  const totalEl = $('#total-tasks');
  const doneEl = $('#completed-tasks');
  const openEl = $('#pending-tasks');
  const countEl = $('#tasks-count');

  const searchInput = $('#task-search');
  const segButtons = $$('.seg-btn');
  const priorityFilter = $('#priority-filter');
  const sortSelect = $('#sort-select');

  const addBtn = $('#open-add');
  const dialog = $('#task-dialog');
  const form = $('#task-form');
  const nameInput = $('#task-name');
  const priorityInput = $('#task-priority');
  const deadlineInput = $('#task-deadline');
  const nameError = $('#task-name-error');
  const deadlineError = $('#task-deadline-error');
  const dialogTitle = $('#dialog-title');
  const saveBtn = $('#dialog-save');
  const cancelBtn = $('#dialog-cancel');
  const closeBtn = $('#dialog-close');
  const statsRoot = $('#stats-content');

  // ---------- рендер ----------
  const tagInput = $('#task-tags');
  const tagOptions = $('#tag-options');
  const from = $('#deadline-from');
  const to = $('#deadline-to');
  const match = $('#tag-match');
  const selectedTags = new Set();
  function renderTagOptions() {
    const tags = [...new Set(state.tasks.flatMap(task => task.tags || []))].sort((a, b) => a.localeCompare(b, 'ru'));
    for (const tag of selectedTags) if (!tags.includes(tag)) selectedTags.delete(tag);
    tagOptions.replaceChildren(...tags.map(tag => {
      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'tag-chip';
      button.textContent = tag;
      button.setAttribute('aria-pressed', String(selectedTags.has(tag)));
      button.addEventListener('click', () => {
        if (selectedTags.has(tag)) selectedTags.delete(tag); else selectedTags.add(tag);
        renderTasksView();
        [...tagOptions.children].find(chip => chip.textContent === tag)?.focus();
      });
      return button;
    }));
  }
  for (const field of [from, to, match]) field.addEventListener('change', renderTasksView);
  $('#reset-filters').addEventListener('click', () => {
    selectedTags.clear();
    from.value = to.value = searchInput.value = '';
    match.value = priorityFilter.value = 'all';
    sortSelect.value = state.filters.sort = 'deadline-asc';
    state.filters.search = '';
    state.filters.priority = 'all';
    segButtons.find(button => button.dataset.filter === 'all' || button.dataset.status === 'all')?.click();
    renderTasksView();
  });
  function renderTasksView() {
    renderTagOptions();
    Object.assign(state.filters, { deadlineFrom: from.value, deadlineTo: to.value, tags: [...selectedTags], tagMatch: match.value });
    $('#filter-error').hidden = !(from.value && to.value && from.value > to.value);
    const total = state.tasks.length;
    const done = state.tasks.filter(function (t) { return t.status; }).length;
    totalEl.textContent = total;
    doneEl.textContent = done;
    openEl.textContent = total - done;
    countEl.textContent = total + ' ' + TM.util.plural(total);
    TM.tasks.render(tasksList, TM.filters.apply(state.tasks, state.filters), total);
  }

  function renderAll() {
    renderTasksView();
    TM.statistics.render(state.tasks, statsRoot);
  }

  async function refresh() {
    state.tasks = await TM.api.getTasks();
    renderAll();
  }

  // ---------- навигация ----------
  function switchView(view) {
    state.view = view;
    navItems.forEach(function (b) { b.classList.toggle('is-active', b.dataset.view === view); });
    views.tasks.hidden = (view !== 'tasks');
    views.stats.hidden = (view !== 'stats');
    if (view === 'stats') TM.statistics.render(state.tasks, statsRoot);
    const title = $('#view-' + view + ' .view-title');
    if (title) title.focus();
  }

  // Приложение использует только светлое оформление.
  function syncThemeButtons() {
    document.documentElement.dataset.theme = 'light';
    themeToggles.forEach(function (button) { button.remove(); });
  }

  // ---------- форма (диалог) ----------
  function setError(input, el, msg) {
    input.classList.add('is-invalid');
    input.setAttribute('aria-invalid', 'true');
    el.textContent = msg;
    el.hidden = false;
  }
  function clearError(input, el) {
    input.classList.remove('is-invalid');
    input.removeAttribute('aria-invalid');
    el.textContent = '';
    el.hidden = true;
  }
  function clearErrors() { clearError(nameInput, nameError); clearError(deadlineInput, deadlineError); }

  function openDialog(task, returnFocus) {
    state.editingId = task ? task.id : null;
    state.returnFocus = returnFocus || addBtn;
    clearErrors();
    form.reset();
    if (task) {
      dialogTitle.textContent = 'Редактировать задачу';
      saveBtn.textContent = 'Сохранить';
      nameInput.value = task.name;
      priorityInput.value = String(task.priority);
      deadlineInput.value = task.deadline;
      tagInput.value = (task.tags || []).join(', ');
    } else {
      dialogTitle.textContent = 'Новая задача';
      saveBtn.textContent = 'Добавить';
      priorityInput.value = '3';
    }
    if (!dialog.open) dialog.showModal();
    nameInput.focus();
  }

  function closeDialog() { if (dialog.open) dialog.close(); }

  async function handleSave() {
    const name = nameInput.value.trim();
    const priority = Math.min(5, Math.max(1, Number(priorityInput.value) || 3));
    const deadline = deadlineInput.value;
    const tags = [...new Set(tagInput.value.split(',').map(tag => tag.trim()).filter(Boolean))];
    let ok = true;
    if (!name) { setError(nameInput, nameError, 'Укажите название задачи.'); ok = false; }
    else { clearError(nameInput, nameError); }
    if (!deadline) { setError(deadlineInput, deadlineError, 'Выберите срок выполнения.'); ok = false; }
    else { clearError(deadlineInput, deadlineError); }
    if (!ok) { (name ? deadlineInput : nameInput).focus(); return; }

    if (state.editingId) {
      await TM.api.updateTask(state.editingId, { name: name, priority: priority, deadline: deadline, tags: tags });
    } else {
      await TM.api.createTask({ name: name, priority: priority, status: false, deadline: deadline, tags: tags });
    }
    await refresh();
    closeDialog();
  }

  // ---------- действия над задачами ----------
  async function toggleTask(id) {
    const t = state.tasks.find(function (x) { return x.id === id; });
    if (!t) return;
    await TM.api.updateTask(id, { status: !t.status });
    await refresh();
    const next = tasksList.querySelector('.task-check[data-id="' + id + '"]');
    (next || searchInput).focus();
  }

  async function handleDelete(btn) {
    if (!btn.classList.contains('is-confirm')) {
      btn.classList.add('is-confirm');
      btn.setAttribute('aria-label', 'Подтвердить удаление');
      clearTimeout(btn._t);
      btn._t = setTimeout(function () {
        btn.classList.remove('is-confirm');
        btn.setAttribute('aria-label', 'Удалить задачу');
      }, 3000);
      return;
    }
    clearTimeout(btn._t);
    await TM.api.deleteTask(btn.dataset.id);
    await refresh();
    (tasksList.querySelector('.task-check') || searchInput).focus();
  }

  function openEdit(id) {
    const t = state.tasks.find(function (x) { return x.id === id; });
    if (!t) return;
    openDialog(t, function () { return tasksList.querySelector('.task-edit[data-id="' + id + '"]') || addBtn; });
  }

  // ---------- события ----------
  function bindEvents() {
    navItems.forEach(function (btn) {
      btn.addEventListener('click', function () { switchView(btn.dataset.view); });
    });

    searchInput.addEventListener('input', function () { state.filters.search = searchInput.value; renderTasksView(); });
    segButtons.forEach(function (btn) {
      btn.addEventListener('click', function () {
        state.filters.status = btn.dataset.status;
        segButtons.forEach(function (b) { b.classList.toggle('is-active', b === btn); });
        renderTasksView();
      });
    });
    priorityFilter.addEventListener('change', function () { state.filters.priority = priorityFilter.value; renderTasksView(); });
    sortSelect.addEventListener('change', function () { state.filters.sort = sortSelect.value; renderTasksView(); });

    addBtn.addEventListener('click', function () { openDialog(null, addBtn); });
    saveBtn.addEventListener('click', handleSave);
    cancelBtn.addEventListener('click', closeDialog);
    closeBtn.addEventListener('click', closeDialog);

    form.addEventListener('keydown', function (e) {
      if (e.key === 'Enter' && e.target && e.target.tagName !== 'TEXTAREA') { e.preventDefault(); handleSave(); }
    });

    nameInput.addEventListener('input', function () { clearError(nameInput, nameError); });
    deadlineInput.addEventListener('change', function () { clearError(deadlineInput, deadlineError); });

    dialog.addEventListener('close', function () {
      const f = state.returnFocus;
      const el = (typeof f === 'function') ? f() : f;
      if (el && document.contains(el)) el.focus();
      else addBtn.focus();
    });

    tasksList.addEventListener('click', function (e) {
      const check = e.target.closest('.task-check');
      if (check) { toggleTask(check.dataset.id); return; }
      const del = e.target.closest('.task-delete');
      if (del) { handleDelete(del); return; }
      const edit = e.target.closest('.task-edit');
      if (edit) { openEdit(edit.dataset.id); return; }
      const body = e.target.closest('.task-body');
      if (body) { openEdit(body.dataset.id); return; }
    });
    tasksList.addEventListener('keydown', function (e) {
      if ((e.key === 'Enter' || e.key === ' ') && e.target && e.target.classList && e.target.classList.contains('task-body')) {
        e.preventDefault();
        openEdit(e.target.dataset.id);
      }
    });
  }

  // ---------- старт ----------
  async function init() {
    bindEvents();
    syncThemeButtons();
    state.tasks = await TM.api.getTasks();
    renderAll();
  }

  init();
})();
