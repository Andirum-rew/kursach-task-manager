// Точка входа: проверка сессии, переключение разделов, общая перезагрузка данных.
import * as api from './api.js';
import { state, setRefresh, setSwitchView } from './state.js';
import { $, toast } from './utils.js';
import { initAuth, showAuth } from './auth.js';
import { initFilters } from './filters.js';
import { initTags, renderTags } from './tags.js';
import { initTasks, loadVisible } from './tasks.js';
import { initDependencies, renderDeps } from './dependencies.js';
import { initStats, renderStats } from './statistics.js';
import { clearAdmin, renderAdmin } from './admin.js';
import { initImport } from './import.js';

let started = false;
let refreshToken = 0;

// Загружает все задачи и перерисовывает то, что сейчас видно.
async function refreshAll() {
  const token = ++refreshToken;
  try {
    const { data } = await api.tasks.list({});
    if (token !== refreshToken) return;
    state.all = data;
  } catch (error) {
    if (error.status !== 401) toast(error.message, { error: true });
    return;
  }
  renderTags();
  const jobs = [loadVisible()];
  if (state.view === 'deps') jobs.push(renderDeps());
  if (state.view === 'stats') jobs.push(renderStats());
  await Promise.all(jobs);
}

function switchView(name) {
  if (name === 'admin' && state.user?.role !== 'admin') return;
  state.view = name;
  for (const button of document.querySelectorAll('.nav-item')) {
    if (button.dataset.view === name) button.setAttribute('aria-current', 'page');
    else button.removeAttribute('aria-current');
  }
  for (const section of document.querySelectorAll('.view')) section.hidden = section.id !== `view-${name}`;
  $(`title-${name}`).focus({ preventScroll: true });
  window.scrollTo({ top: 0 });
  if (name === 'deps') renderDeps();
  if (name === 'stats') renderStats();
  if (name === 'admin') renderAdmin();
}

function enterApp(user) {
  state.user = user;
  $('auth').hidden = true;
  $('app').hidden = false;
  $('user-login').textContent = user.login;
  $('admin-nav').hidden = user.role !== 'admin';
  if (!started) {
    started = true;
    initFilters();
    initTags();
    initTasks();
    initDependencies();
    initStats();
    initImport();
    for (const button of document.querySelectorAll('.nav-item')) {
      button.addEventListener('click', () => switchView(button.dataset.view));
    }
    $('logout').addEventListener('click', async () => {
      try { await api.auth.logout(); } catch { /* сессия и так закончилась */ }
      leaveApp();
    });
  }
  switchView('tasks');
  refreshAll();
}

function leaveApp(message = '') {
  state.user = null;
  clearAdmin();
  state.all = [];
  const dlg = $('task-dialog');
  if (dlg.open) dlg.close();
  showAuth(message);
}

setRefresh(refreshAll);
setSwitchView(switchView);

// Сервер ответил 401: сессия закончилась или её нет.
window.addEventListener('tm:unauthorized', () => {
  if (state.user) leaveApp('Сессия закончилась. Войдите снова.');
});

initAuth(enterApp);

(async function boot() {
  try {
    enterApp(await api.auth.me());
  } catch (error) {
    showAuth(error.status === 0 ? error.message : '');
  }
})();
