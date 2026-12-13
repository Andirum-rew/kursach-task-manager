// Импорт задач из CSV или JSON.
import * as api from './api.js';
import { refresh } from './state.js';
import { $, plural } from './utils.js';

function setMessage(kind, text) {
  const error = $('import-error');
  const ok = $('import-ok');
  error.hidden = kind !== 'error';
  ok.hidden = kind !== 'ok';
  (kind === 'error' ? error : ok).textContent = text || '';
}

export function initImport() {
  const input = $('import-file');
  const drop = $('drop');

  input.addEventListener('change', () => {
    $('drop-name').textContent = input.files[0] ? input.files[0].name : 'Выберите файл CSV или JSON';
    setMessage('', '');
  });
  for (const name of ['dragenter', 'dragover']) drop.addEventListener(name, () => drop.classList.add('is-over'));
  for (const name of ['dragleave', 'drop']) drop.addEventListener(name, () => drop.classList.remove('is-over'));

  $('import-form').addEventListener('submit', async (event) => {
    event.preventDefault();
    const file = input.files[0];
    if (!file) return setMessage('error', 'Выберите файл.');
    const extension = file.name.split('.').pop().toLowerCase();
    if (extension !== 'csv' && extension !== 'json') return setMessage('error', 'Нужен файл с расширением .csv или .json.');

    const mode = document.querySelector('input[name="import-mode"]:checked').value;
    if (mode === 'replace' && !window.confirm('Все текущие задачи и связи между ними будут удалены. Продолжить?')) return;

    const button = $('import-run');
    button.disabled = true;
    setMessage('', '');
    try {
      const result = await api.tasks.importFile(file, extension, mode);
      const n = result.imported;
      setMessage('ok', `Загружено ${n} ${plural(n, 'задача', 'задачи', 'задач')}.`);
      input.value = '';
      $('drop-name').textContent = 'Выберите файл CSV или JSON';
      refresh();
    } catch (error) {
      // Импорт атомарный: при ошибке в файле не добавилось ничего.
      if (error.status !== 401) setMessage('error', `${error.message} Ни одна задача не добавлена.`);
    } finally {
      button.disabled = false;
    }
  });
}
