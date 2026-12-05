'use strict';
let dependencyRequest = 0;
async function renderDependencies() {
  const request = ++dependencyRequest;
  const form = $('dependency-form');
  const byId = new Map(allTasks.map(task => [String(task.id), task]));
  for (const name of ['taskId', 'dependsOn']) {
    const select = form.elements[name];
    const current = select.value;
    const placeholder = element('option', 'Выберите задачу');
    placeholder.value = '';
    select.replaceChildren(placeholder, ...allTasks.map(task => { const option = element('option', task.name); option.value = task.id; return option; }));
    if (byId.has(current)) select.value = current;
  }
  form.querySelector('button').disabled = allTasks.length < 2;
  const list = $('dependency-list');
  const order = $('recommendations');
  for (const container of [list, order]) container.replaceChildren(element('p', 'Загрузка…', 'empty'));
  try {
    const [links, recommendations] = await Promise.all([taskApi.dependencies(), taskApi.recommendations()]);
    if (request !== dependencyRequest) return;
    list.replaceChildren(...(links.length ? links.map(link => {
      const row = element('div', null, 'relation');
      const remove = button('Удалить', () => busy(remove, async () => {
        await taskApi.unlink(link.taskId, link.dependsOn);
        await renderDependencies();
      }, showError), 'danger');
      row.append(element('span', `${byId.get(String(link.taskId))?.name ?? link.taskId} зависит от «${byId.get(String(link.dependsOn))?.name ?? link.dependsOn}»`), remove);
      return row;
    }) : [element('p', 'Связей пока нет.', 'empty')]));
    renderOrdered(order, recommendations, 'Нет задач для рекомендаций.');
  } catch (error) {
    if (request !== dependencyRequest) return;
    for (const container of [list, order]) container.replaceChildren(element('p', errorText(error), 'empty danger'));
  }
}
$('dependency-form').addEventListener('submit', event => {
  event.preventDefault();
  const form = event.currentTarget;
  message($('notice'));
  busy(form.querySelector('button'), async () => {
    const id = name => allTasks.find(task => String(task.id) === form.elements[name].value)?.id;
    await taskApi.link(id('taskId'), id('dependsOn'));
    await renderDependencies();
  }, showError).finally(() => { form.querySelector('button').disabled = allTasks.length < 2; });
});
