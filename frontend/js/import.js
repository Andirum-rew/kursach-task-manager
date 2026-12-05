'use strict';
$('import-form').addEventListener('submit', event => {
  event.preventDefault();
  const form = event.currentTarget;
  const result = $('import-result');
  busy(form.querySelector('button'), async () => {
    const file = form.elements.file.files[0];
    const format = file?.name.split('.').pop().toLowerCase();
    if (!file || !['csv', 'json'].includes(format)) throw new Error('Выберите файл .csv или .json.');
    message(result, 'Импорт…');
    const response = await taskApi.importFile(file, format);
    const count = typeof response === 'number' ? response : response?.added ?? response?.count ?? response?.imported;
    message(result, Number.isInteger(count) ? `Добавлено задач: ${count}.` : 'Импорт завершён.');
    form.reset();
    await refreshAll();
  }, text => message(result, text, true));
});
