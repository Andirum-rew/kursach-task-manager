// tasks.js — отображение задач (строки списка) и их разметка.
window.TM = window.TM || {};

TM.tasks = (function () {
  function svg(inner) {
    return '<svg class="od-icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' + inner + '</svg>';
  }
  const HEART = '<svg class="od-icon task-heart" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 21.35l-1.45-1.32C5.4 15.36 2 12.28 2 8.5 2 5.42 4.42 3 7.5 3c1.74 0 3.41.81 4.5 2.09C13.09 3.81 14.76 3 16.5 3 19.58 3 22 5.42 22 8.5c0 3.78-3.4 6.86-8.55 11.54L12 21.35z"/></svg>';
  const TRASH = svg('<path d="M4 7h16"/><path d="M9 7V5a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2"/><path d="M6 7l1 12a2 2 0 0 0 2 2h6a2 2 0 0 0 2-2l1-12"/><path d="M10 11v6"/><path d="M14 11v6"/>');
  const PENCIL = svg('<path d="M4 20h4L18.5 9.5a2.1 2.1 0 0 0-3-3L5 17v3Z"/><path d="M13.5 6.5l3 3"/>');

  const MONTHS_SHORT = ['янв', 'фев', 'мар', 'апр', 'мая', 'июн', 'июл', 'авг', 'сен', 'окт', 'ноя', 'дек'];

  function esc(s) {
    return String(s).replace(/[&<>"']/g, function (c) {
      return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c];
    });
  }

  function todayISO() {
    const d = new Date();
    return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0');
  }

  function formatDeadline(iso) {
    if (!iso) return 'без срока';
    const d = new Date(iso + 'T00:00:00');
    if (Number.isNaN(d.getTime())) return iso;
    const sameYear = d.getFullYear() === new Date().getFullYear();
    return d.getDate() + ' ' + MONTHS_SHORT[d.getMonth()] + (sameYear ? '' : ' ' + d.getFullYear());
  }

  function isOverdue(iso) { return !!iso && iso < todayISO(); }

  function row(t) {
    const done = t.status;
    const late = !done && isOverdue(t.deadline);
    const badge = t.priority === 1 ? 'badge badge--p1' : 'badge';
    const meta = formatDeadline(t.deadline) + (late ? ' · просрочено' : '');
    return '<li class="task' + (done ? ' is-done' : '') + (late ? ' is-late' : '') + '" data-id="' + esc(t.id) + '">' +
      '<button type="button" class="task-check" data-id="' + esc(t.id) + '" aria-pressed="' + done + '" aria-label="' + (done ? 'Вернуть в работу' : 'Отметить выполненной') + '">' + HEART + '</button>' +
      '<div class="task-body" data-id="' + esc(t.id) + '" role="button" tabindex="0" aria-label="Редактировать задачу: ' + esc(t.name) + '">' +
        '<div class="task-title">' + esc(t.name) + '</div>' +
        '<div class="task-meta">' +
          '<span class="' + badge + '" title="Приоритет ' + t.priority + '">P' + t.priority + '</span>' +
          '<span class="task-deadline od-nowrap">' + esc(meta) + '</span>' +
          (t.tags || []).map(tag => '<span class="tag-chip">' + esc(tag) + '</span>').join('') +
        '</div>' +
      '</div>' +
      '<div class="task-actions">' +
        '<button type="button" class="task-edit" data-id="' + esc(t.id) + '" aria-label="Редактировать">' + PENCIL + '</button>' +
        '<button type="button" class="task-delete" data-id="' + esc(t.id) + '" aria-label="Удалить задачу">' +
          '<span class="delete-icon">' + TRASH + '</span><span class="delete-text">Точно?</span>' +
        '</button>' +
      '</div>' +
    '</li>';
  }

  function render(container, visible, total) {
    if (visible.length === 0) {
      const title = total === 0 ? 'Пока нет задач' : 'Ничего не найдено';
      const hint = total === 0
        ? 'Нажмите «Добавить» — и первая задача появится здесь.'
        : 'Измените поиск или фильтры, чтобы увидеть задачи.';
      container.innerHTML = '<li class="empty"><p class="empty-title">' + title + '</p><p class="empty-hint">' + hint + '</p></li>';
      return;
    }
    container.innerHTML = visible.map(row).join('');
  }

  return { row: row, render: render, formatDeadline: formatDeadline, isOverdue: isOverdue, esc: esc, svg: svg };
})();
