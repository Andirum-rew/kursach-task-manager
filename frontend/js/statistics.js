// Статистика и поиск самых приоритетных задач (Top-N).
import * as api from './api.js';
import { $, el, clear, formatDate, formatMicros, plural, toast } from './utils.js';

export async function renderStats() {
  const body = clear($('stats-body'));
  try {
    const s = await api.tasks.statistics();
    if (s.total === 0) {
      body.append(el('p', { class: 'side-note' }, 'Пока нет ни одной задачи, считать нечего.'));
      return;
    }
    const percent = Math.round((s.completed / s.total) * 100);
    body.append(
      el('p', { class: 'progress-line' }, 'Выполнено ', el('span', { class: 'num' }, `${s.completed} из ${s.total}`)),
      el('div', { class: 'progress', role: 'progressbar', 'aria-valuemin': '0', 'aria-valuemax': '100', 'aria-valuenow': String(percent), 'aria-label': 'Доля выполненных задач' },
        el('i', { style: `width:${percent}%` })),
      el('p', { class: 'facts' }, `${percent}% сделано, ${s.uncompleted} ${plural(s.uncompleted, 'задача осталась', 'задачи остались', 'задач осталось')}`
        + (s.overdueTasks ? `, из них просрочено ${s.overdueTasks}` : '') + '.'));

    const max = Math.max(1, ...Object.values(s.priorityDistribution));
    const bars = el('div', { class: 'bars', role: 'list', 'aria-label': 'Задачи по приоритетам' });
    for (let p = 1; p <= 5; p += 1) {
      const n = s.priorityDistribution[String(p)] || 0;
      bars.append(el('div', { class: 'bar-row', role: 'listitem' },
        el('span', { class: `prio p${p}` }, String(p)),
        el('div', { class: 'bar-track' }, el('i', { class: `p${p}`, style: `width:${(n / max) * 100}%` })),
        el('span', { class: 'n' }, String(n))));
    }
    body.append(el('h2', { class: 'section-title section-title--gap' }, 'По приоритетам'), bars);
  } catch (error) {
    if (error.status !== 401) body.append(el('p', { class: 'form-error' }, error.message));
  }
}

function topBlock(title, tasks, elapsed) {
  const list = el('ol', { class: 'order-list' });
  for (const task of tasks) {
    list.append(el('li', {},
      el('span', { class: `prio p${task.priority}` }, String(task.priority)),
      el('span', { class: 'name' }, task.name),
      el('span', { class: 'deadline' }, formatDate(task.deadline))));
  }
  if (tasks.length === 0) list.append(el('li', {}, el('span', { class: 'side-note' }, 'Задач нет.')));
  return el('div', { class: 'top-block' },
    el('h3', {}, title, el('span', { class: 'time' }, formatMicros(elapsed))), list);
}

function readN() {
  const text = $('top-n').value.trim();
  const n = Number(text);
  const box = $('top-error');
  if (!/^\d+$/.test(text) || n < 1) {
    box.textContent = 'Введите целое число от 1.';
    box.hidden = false;
    return 0;
  }
  box.hidden = true;
  return n;
}

const METHOD_TITLE = { sort: 'Полная сортировка', bst: 'Двоичное дерево поиска' };

export function initStats() {
  $('top-form').addEventListener('submit', async (event) => {
    event.preventDefault();
    const n = readN();
    if (!n) return;
    const method = $('top-methods').hidden ? 'sort' : document.querySelector('input[name="top-method"]:checked').value;
    const out = clear($('top-result'));
    try {
      const { data, elapsed } = await api.tasks.top(n, method);
      out.append(topBlock($('top-methods').hidden ? 'Самые приоритетные задачи' : METHOD_TITLE[method], data, $('top-methods').hidden ? NaN : elapsed));
    } catch (error) {
      if (error.status !== 401) toast(error.message, { error: true });
    }
  });

  $('top-compare').addEventListener('click', async () => {
    const n = readN();
    if (!n) return;
    const out = clear($('top-result'));
    try {
      const [a, b] = await Promise.all([api.tasks.top(n, 'sort'), api.tasks.top(n, 'bst')]);
      const same = JSON.stringify(a.data.map((t) => t.priority)) === JSON.stringify(b.data.map((t) => t.priority));
      out.append(
        el('div', { class: 'compare' }, topBlock(METHOD_TITLE.sort, a.data, a.elapsed), topBlock(METHOD_TITLE.bst, b.data, b.elapsed)),
        el('p', { class: 'side-note', style: 'margin-top:1rem' }, same
          ? 'Приоритеты в обоих результатах совпадают. Время работы алгоритмов зависит от числа задач, на малых списках разница мала.'
          : 'Приоритеты в результатах различаются: проверьте данные.'));
    } catch (error) {
      if (error.status !== 401) toast(error.message, { error: true });
    }
  });
}
