import { analytics } from './api.js';
import { state } from './state.js';
import { $, el } from './utils.js';

let version = 0;

export function updateAnalyticsAccess(user) {
  version++;
  $('analytics-nav').hidden = !(user?.role === 'owner' || user?.analytics);
  $('analytics-body').replaceChildren();
  $('analytics-status').textContent = '';
  $('measure').disabled = false;
}

function chart(title, rows, unit = '') {
  const max = Math.max(1, ...rows.map(([, value]) => value));
  return el('section', {}, el('h2', { class: 'section-title section-title--gap' }, title),
    ...rows.map(([label, value]) => el('div', { class: 'analytics-row' },
      el('span', {}, label), el('div', { class: 'bar-track', 'aria-hidden': 'true' },
        el('i', { style: `display:block;height:100%;background:var(--violet);width:${value / max * 100}%` })),
      el('span', {}, `${value}${unit}`))));
}

export async function renderAnalytics(measure = false) {
  if ($('analytics-nav').hidden) return;
  const user = state.user;
  const token = ++version;
  const status = $('analytics-status');
  const button = $('measure');
  button.disabled = true;
  status.textContent = measure ? 'Выполняются замеры…' : 'Загрузка…';
  try {
    const data = await analytics.get(measure);
    if (token !== version || user !== state.user) return;
    const rows = [chart('Аккаунты по ролям', [['Владелец', data.accounts.owner], ['Администраторы', data.accounts.admin], ['Пользователи', data.accounts.user]]),
      chart('Обращения в поддержку', [['Без ответа', data.tickets.pending], ['С ответом', data.tickets.answered]])];
    if (data.sorting) rows.push(
      el('p', { class: 'side-note section-title--gap' }, '1 000 тестовых задач · медиана 5 запусков · топ-10'),
      chart('Сортировка по приоритету', [['Быстрая', data.sorting.quick], ['Слиянием', data.sorting.merge], ['Вставками', data.sorting.insertion]], ' мкс'),
      chart('Выбор самых приоритетных', [['Полная сортировка', data.top.sort], ['Дерево с построением', data.top.bst]], ' мкс'));
    $('analytics-body').replaceChildren(...rows);
    status.textContent = '';
  } catch (error) {
    if (token === version && user === state.user) {
      $('analytics-body').replaceChildren();
      status.textContent = error.status === 403 ? 'Нет доступа к аналитике.' : error.message;
    }
  } finally {
    if (token === version) button.disabled = false;
  }
}
