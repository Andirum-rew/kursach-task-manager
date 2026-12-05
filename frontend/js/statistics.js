'use strict';
function renderMetrics(stats) {
  const total = stats?.total ?? allTasks.length;
  const done = stats?.completed ?? allTasks.filter(task => task.status).length;
  const pending = stats?.uncompleted ?? total - done;
  $('metrics').replaceChildren(...[['Всего задач', total], ['Выполнено', done], ['В работе', pending]].map(([label, count]) => {
    const card = element('div', null, 'metric');
    card.append(element('strong', count), element('span', label));
    return card;
  }));
  const percentage = total ? Math.round(done / total * 100) : 0;
  const progress = element('progress');
  progress.max = 100;
  progress.value = percentage;
  progress.setAttribute('aria-label', 'Доля выполненных задач');
  const chart = element('div', null, 'chart');
  const counts = Array.from({ length: 5 }, (_, i) => stats?.priorityDistribution?.[i + 1] ?? allTasks.filter(task => task.priority === i + 1).length);
  counts.forEach((value, i) => {
    const row = element('div', null, 'chart-column');
    const track = element('div', null, 'chart-track');
    const bar = element('div', null, `chart-bar priority-${i + 1}`);
    bar.style.height = `${value / Math.max(1, ...counts) * 100}%`;
    track.setAttribute('aria-hidden', 'true');
    track.append(bar);
    row.append(element('strong', value), track, element('span', `Приоритет ${i + 1}`));
    chart.append(row);
  });
  $('statistics').replaceChildren(element('h2', 'Прогресс'), element('p', `Всего: ${total} · Выполнено: ${done} · В работе: ${pending}`), element('p', `${percentage}% выполнено`), progress, chart);
}
function renderOrdered(container, tasks, empty) {
  if (!tasks.length) { container.replaceChildren(element('p', empty, 'empty')); return; }
  const list = element('ol');
  for (const task of tasks) list.append(element('li', `${task.name} · приоритет ${task.priority}`));
  container.replaceChildren(list);
  if (Number.isFinite(tasks.elapsedMs)) container.append(element('p', `Время: ${tasks.elapsedMs.toFixed(2)} мс`, 'muted'));
}
$('top-form').addEventListener('submit', event => {
  event.preventDefault();
  const form = event.currentTarget;
  $('top-results').replaceChildren(element('p', 'Загрузка…', 'empty'));
  busy(form.querySelector('button'), async () => {
    const tasks = await taskApi.top(Number(form.elements.n.value), form.elements.method.value);
    renderOrdered($('top-results'), tasks, 'Пока нет задач.');
  }, text => $('top-results').replaceChildren(element('p', text, 'empty danger')));
});
