'use strict';
let allTasks = [];
let visibleRequest = 0;
let dataRequest = 0;
const showError = text => message($('notice'), text, true);
async function loadVisible() {
  const request = ++visibleRequest;
  const list = $('tasks-list');
  list.setAttribute('aria-busy', 'true');
  list.replaceChildren(element('p', 'Загрузка задач…', 'empty'));
  $('tasks-count').textContent = '';
  try {
    const query = taskQuery();
    if (query.deadlineFrom && query.deadlineTo && query.deadlineFrom > query.deadlineTo) throw new Error('Начало периода не может быть позже его окончания.');
    if (query.priorityMin && query.priorityMax && Number(query.priorityMin) > Number(query.priorityMax)) throw new Error('Проверьте диапазон приоритетов.');
    const tasks = await taskApi.list(query);
    if (request === visibleRequest) {
      renderTasks(tasks);
      if (Number.isFinite(tasks.elapsedMs)) $('tasks-count').textContent += ` · ${tasks.elapsedMs.toFixed(2)} мс`;
    }
  } catch (error) {
    if (request === visibleRequest) list.replaceChildren(element('p', errorText(error), 'empty danger'), button('Повторить', loadVisible));
  } finally {
    if (request === visibleRequest) list.setAttribute('aria-busy', 'false');
  }
}
async function loadStatistics(request) {
  try {
    const stats = await taskApi.statistics();
    if (request === dataRequest) renderMetrics(stats);
  } catch (error) {
    if (request === dataRequest) $('statistics').append(element('p', `Статистика сервера недоступна: ${errorText(error)}`, 'danger'));
  }
}
async function refreshAll() {
  const request = ++dataRequest;
  message($('notice'));
  try {
    const tasks = await taskApi.list();
    if (request !== dataRequest) return;
    allTasks = tasks;
    renderTags();
    renderMetrics();
    $('top-results').replaceChildren();
    await Promise.all([loadVisible(), ...(!$('view-dependencies').hidden ? [renderDependencies()] : []), ...(taskApi.statistics ? [loadStatistics(request)] : [])]);
  } catch (error) {
    if (request !== dataRequest) return;
    showError(errorText(error));
    $('tasks-list').setAttribute('aria-busy', 'false');
    $('tasks-list').replaceChildren(element('p', 'Не удалось загрузить задачи.', 'empty danger'), button('Повторить', refreshAll));
  }
}
const navButtons = [...document.querySelectorAll('nav [data-view]')];
for (const tab of navButtons) tab.addEventListener('click', () => {
  for (const control of navButtons) {
    $('view-' + control.dataset.view).hidden = control !== tab;
    if (control === tab) control.setAttribute('aria-current', 'page'); else control.removeAttribute('aria-current');
  }
  message($('notice'));
  if (tab.dataset.view === 'dependencies') renderDependencies();
});
$('mode').textContent = TASK_CONFIG.apiBase ? 'Task Manager · серверный режим' : 'Task Manager · задачи сохраняются в этом браузере';
renderTags();
renderMetrics();
refreshAll();
