import * as api from './api.js';
import { state } from './state.js';
import { $ } from './utils.js';

const roles = { owner: 'Владелец', admin: 'Администратор', user: 'Пользователь' };
let version = 0;

export function updateAdminAccess(user) {
  ++version;
  $('admin-nav').hidden = !['owner', 'admin'].includes(user?.role);
  $('admin-users').replaceChildren();
  $('admin-status').textContent = '';
}

export async function renderAdmins(notice = '') {
  if ($('admin-nav').hidden) return;
  const token = ++version;
  const list = $('admin-users');
  const status = $('admin-status');
  list.replaceChildren();
  status.textContent = 'Загрузка пользователей…';
  try {
    const { users } = await api.admin.users();
    if (token !== version || state.view !== 'admin') return;
    for (const user of users) {
      const row = document.createElement('li');
      const label = document.createElement('span');
      label.textContent = `${user.login} — ${roles[user.role]}`;
      row.append(label);
      if (user.role === 'user') {
        const grant = document.createElement('button');
        grant.type = 'button';
        grant.className = 'btn';
        grant.textContent = 'Назначить администратором';
        grant.setAttribute('aria-label', `Назначить администратором: ${user.login}`);
        grant.addEventListener('click', async () => {
          if (!window.confirm(`Назначить ${user.login} администратором?`)) return;
          grant.disabled = true;
          try {
            await api.admin.grant(user.id);
            if (token === version && state.view === 'admin') await renderAdmins(`${user.login} теперь администратор.`);
          } catch (error) {
            if (token === version) status.textContent = error.message;
          } finally {
            grant.disabled = false;
          }
        });
        row.append(grant);
      }
      list.append(row);
    }
    status.textContent = notice;
  } catch (error) {
    if (token === version) status.textContent = error.message;
  }
}
