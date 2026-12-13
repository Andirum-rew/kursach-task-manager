// Точка входа: проверка сессии, переключение разделов, общая перезагрузка данных.
import * as api from './api.js';
import { state, setRefresh, setSwitchView } from './state.js';
import { $, toast } from './utils.js';
import { initAuth, showAuth } from './auth.js';
import { initFilters, updateSortAccess } from './filters.js';
import { initTags, renderTags } from './tags.js';
import { initTasks, loadVisible } from './tasks.js';
import { initDependencies, renderDeps } from './dependencies.js';
import { initStats, renderStats } from './statistics.js';
import { initImport } from './import.js';
import { filterAdmins, renderAdmins, updateAdminAccess } from './admin.js';
import { initSupport, loadAudit, renderSupport, watchSupport } from './support.js';

const themeToggle = $('theme-toggle');
const systemTheme = window.matchMedia('(prefers-color-scheme: dark)');
let savedTheme;
try { savedTheme = localStorage.getItem('velnora-theme'); } catch { /* хранилище недоступно */ }
function applyTheme(theme) {
  document.documentElement.dataset.theme = theme;
  themeToggle.setAttribute('aria-pressed', String(theme === 'dark'));
}
applyTheme(savedTheme || (systemTheme.matches ? 'dark' : 'light'));
systemTheme.addEventListener('change', event => {
  if (!savedTheme) applyTheme(event.matches ? 'dark' : 'light');
});
themeToggle.addEventListener('click', () => {
  savedTheme = document.documentElement.dataset.theme === 'dark' ? 'light' : 'dark';
  applyTheme(savedTheme);
  try { localStorage.setItem('velnora-theme', savedTheme); } catch { /* хранилище недоступно */ }
});

import { renderAnalytics, updateAnalyticsAccess } from './analytics.js';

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
  if (name === 'admin') renderAdmins();
  if (name === 'support') renderSupport();
  if (name === 'audit') loadAudit();
  if (name === 'analytics') renderAnalytics();
}

async function saveAccount(event) {
  event.preventDefault();
  const form = event.currentTarget;
  const status = $('account-status');
  const save = $('account-save');
  const login = $('account-login').value.trim();
  const password = $('account-password').value;
  if (password !== $('account-confirm').value) {
    status.textContent = 'Новые пароли не совпадают.';
    return;
  }
  if (!login && !password) {
    status.textContent = 'Укажи новый логин или пароль.';
    return;
  }
  save.disabled = true;
  status.textContent = '';
  try {
    await api.auth.update({ currentPassword: $('account-current').value,
      ...(login ? { login } : {}), ...(password ? { password } : {}) });
    form.reset();
    if (password) {
      leaveApp('Пароль изменён. Войди снова.');
    } else if (state.user) {
      state.user.login = login;
      $('user-login').textContent = login;
      status.textContent = 'Логин изменён.';
    }
  } catch (error) {
    status.textContent = error.message;
  } finally {
    save.disabled = false;
  }
}

function enterApp(user) {
  state.user = user;
  updateSortAccess(user);
  updateAnalyticsAccess(user);
  const staff = ['owner', 'admin'].includes(user.role);
  $('top-methods').hidden = !staff;
  $('top-compare').hidden = !staff;
  $('top-result').replaceChildren();
  updateAdminAccess(user);
  watchSupport(user);
  $('auth').hidden = true;
  $('app').hidden = false;
  $('user-login').textContent = user.login;
  if (!started) {
    started = true;
    initFilters();
    initTags();
    initTasks();
    initDependencies();
    initStats();
    $('measure').addEventListener('click', () => renderAnalytics(true));
    initImport();
    initSupport();
    $('audit-refresh').addEventListener('click', loadAudit);
    for (const button of document.querySelectorAll('.nav-item')) {
      button.addEventListener('click', () => switchView(button.dataset.view));
    }
    $('account-form').addEventListener('submit', saveAccount);
    $('admin-refresh').addEventListener('click', () => renderAdmins());
    $('admin-search').addEventListener('input', filterAdmins);
    $('admin-show-blocked').addEventListener('change', filterAdmins);
    $('admin-role').addEventListener('change', filterAdmins);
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
  updateAdminAccess(null);
  updateAnalyticsAccess(null);
  watchSupport(null);
  $('account-form').reset();
  $('account-status').textContent = '';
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
