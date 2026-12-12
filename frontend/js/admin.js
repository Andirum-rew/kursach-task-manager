import { admin } from './api.js';
import { state } from './state.js';
import { $, clear, el } from './utils.js';

let generation = 0;

export function clearAdmin() {
  generation++;
  clear($('admin-users'));
  $('admin-status').textContent = '';
}

export async function renderAdmin() {
  if (state.user?.role !== 'admin') return;
  clearAdmin();
  const request = generation;
  const status = $('admin-status');
  status.textContent = 'Загрузка…';
  try {
    const users = await admin.list();
    if (request !== generation) return;
    status.textContent = '';
    for (const user of users) {
      const action = user.role === 'admin' ? null : el('button', {
        type: 'button', class: 'btn',
        'aria-label': `${user.blocked ? 'Разблокировать' : 'Заблокировать'} ${user.login}`,
      }, user.blocked ? 'Разблокировать' : 'Заблокировать');
      if (action) action.addEventListener('click', async () => {
        action.disabled = true;
        status.textContent = '';
        try {
          await admin.setBlocked(user.id, !user.blocked);
          if (request === generation) await renderAdmin();
        } catch (error) {
          if (request === generation) status.textContent = error.message;
        } finally {
          action.disabled = false;
        }
      });
      $('admin-users').append(el('li', { class: 'admin-user' },
        el('strong', {}, user.login),
        el('span', {}, user.role === 'admin' ? 'Администратор' : user.blocked ? 'Заблокирован' : 'Активен'), action));
    }
  } catch (error) {
    if (request === generation) status.textContent = error.message;
  }
}
