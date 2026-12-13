import * as api from './api.js';
import { state } from './state.js';
import { $ } from './utils.js';
import { supportTagLabels } from './support-tags.js';

const roles = { owner: 'Владелец', admin: 'Администратор', user: 'Пользователь' };
let version = 0;
let accounts = [];
let busy = false;

export function updateAdminAccess(user) {
  ++version;
  accounts = [];
  busy = false;
  $('admin-nav').hidden = !['owner', 'admin'].includes(user?.role);
  $('admin-users').replaceChildren();
  $('admin-summary').textContent = '';
  $('admin-status').textContent = '';
}

export function filterAdmins() {
  const list = $('admin-users');
  list.replaceChildren();
  const query = $('admin-search').value.trim().toLowerCase();
  const role = $('admin-role').value;
  const filtered = accounts.filter(user => ($('admin-show-blocked').checked || !user.blocked) && (!role || role === user.role) && user.login.toLowerCase().includes(query));
  const count = role => accounts.filter(user => user.role === role).length;
  $('admin-summary').textContent = `Всего: ${accounts.length} · Владельцев: ${count('owner')} · Администраторов: ${count('admin')} · Пользователей: ${count('user')}`;
  if (!filtered.length) {
    const empty = document.createElement('li');
    empty.textContent = 'Аккаунты не найдены.';
    list.append(empty);
  }
  for (const user of filtered) {
    const row = document.createElement('li');
    const label = document.createElement('span');
    label.textContent = `${user.login} — ${roles[user.role]}`;
    row.append(label);
    if (user.blocked) label.append(' · Заблокирован');
    if (user.blockComment) {
      const note = document.createElement('p');
      note.className = 'block-comment';
      note.textContent = `Причина: ${user.blockComment}`;
      label.append(note);
    }
    if (user.role !== 'owner' && (state.user?.role === 'owner' || user.role === 'user')) {
      const block = document.createElement('button');
      block.type = 'button';
      block.className = 'btn';
      block.textContent = user.blocked ? 'Разблокировать' : 'Заблокировать';
      block.addEventListener('click', async () => {
        const comment = user.blocked ? '' : window.prompt(`Заблокировать ${user.login}? Комментарий (необязательно):`);
        if (comment === null) return;
        block.disabled = true;
        try {
          await api.admin.setBlocked(user.id, !user.blocked, comment.trim());
          await renderAdmins();
        } catch (error) { $('admin-status').textContent = error.message; }
        finally { block.disabled = false; }
      });
      row.append(block);
    }
    const revoke = user.role === 'admin' && state.user?.role === 'owner';
    if (user.role === 'user' || revoke) {
      const action = document.createElement('button');
      action.type = 'button';
      action.className = 'btn';
      action.disabled = busy;
      action.textContent = revoke ? 'Снять права' : 'Назначить администратором';
      action.setAttribute('aria-label', `${action.textContent}: ${user.login}`);
      action.addEventListener('click', async () => {
        if (busy || !window.confirm(`${action.textContent}: ${user.login}?`)) return;
        const token = version;
        busy = true;
        filterAdmins();
        try {
          await (revoke ? api.admin.revoke(user.id) : api.admin.grant(user.id));
          if (token === version && state.view === 'admin') await renderAdmins(`Роль ${user.login} обновлена.`);
        } catch (error) {
          if (token === version) $('admin-status').textContent = error.message;
        } finally {
          if (token === version) {
            busy = false;
            filterAdmins();
          }
        }
      });
      row.append(action);
    }
    if (user.role === 'admin' && state.user?.role === 'owner') {
      const setting = document.createElement('label');
      setting.className = 'support-setting';
      const checkbox = document.createElement('input');
      checkbox.type = 'checkbox';
      checkbox.checked = user.supportNotifications;
      checkbox.disabled = busy;
      setting.append(checkbox, ' Уведомления поддержки');
      checkbox.addEventListener('change', async () => {
        checkbox.disabled = true;
        try {
          await api.admin.supportNotifications(user.id, checkbox.checked);
          user.supportNotifications = checkbox.checked;
          $('admin-status').textContent = `Уведомления для ${user.login} обновлены.`;
        } catch (error) {
          checkbox.checked = user.supportNotifications;
          $('admin-status').textContent = error.message;
        } finally {
          checkbox.disabled = false;
        }
      });
      const access = document.createElement('label');
      access.className = 'support-setting';
      const analytics = document.createElement('input');
      analytics.type = 'checkbox';
      analytics.checked = Boolean(user.analytics);
      analytics.addEventListener('change', async () => {
        analytics.disabled = true;
        try {
          await api.analytics.set(user.id, analytics.checked);
          user.analytics = analytics.checked;
          $('admin-status').textContent = 'Доступ к аналитике обновлён.';
        } catch (error) {
          analytics.checked = Boolean(user.analytics);
          $('admin-status').textContent = error.message;
        } finally { analytics.disabled = false; }
      });
      access.append(analytics, ' Доступ к аналитике');
      row.append(setting, access, supportTagSettings(user, checkbox));
    }
    list.append(row);
  }
}

function supportTagSettings(user, notifications) {
  const form = document.createElement('form');
  const fields = document.createElement('fieldset');
  fields.className = 'admin-support-tags';
  const legend = document.createElement('legend');
  legend.textContent = 'Доступ к категориям поддержки';
  fields.append(legend);
  const checkboxes = Object.entries(supportTagLabels).map(([tag, title]) => {
    const label = document.createElement('label');
    label.className = 'support-setting';
    const checkbox = document.createElement('input');
    checkbox.type = 'checkbox';
    checkbox.value = tag;
    checkbox.checked = (user.supportTags ?? []).includes(tag);
    label.append(checkbox, title);
    fields.append(label);
    return checkbox;
  });
  const addsCategory = () => checkboxes.some(box => box.checked && !(user.supportTags ?? []).includes(box.value));
  fields.addEventListener('change', () => {
    if (busy) return;
    notifications.checked = addsCategory() || Boolean(user.supportNotifications);
    notifications.disabled = addsCategory();
  });
  const save = document.createElement('button');
  save.className = 'btn';
  save.textContent = 'Сохранить доступ';
  fields.append(save);
  form.append(fields);
  form.addEventListener('submit', async event => {
    event.preventDefault();
    if (busy) return;
    const token = version;
    const tags = checkboxes.filter(checkbox => checkbox.checked).map(checkbox => checkbox.value);
    busy = true;
    fields.disabled = true;
    try {
      await api.admin.supportTags(user.id, tags);
      if (token !== version) return;
      await renderAdmins(`Доступ для ${user.login} обновлён.`);
    } catch (error) {
      if (token === version) $('admin-status').textContent = error.message;
    } finally {
      if (token === version) busy = false;
      fields.disabled = false;
    }
  });
  return form;
}

export async function renderAdmins(notice = '') {
  if ($('admin-nav').hidden) return;
  const token = ++version;
  const status = $('admin-status');
  busy = true;
  $('admin-users').replaceChildren();
  status.textContent = 'Загрузка пользователей…';
  try {
    const { users } = await api.admin.users();
    if (token !== version) return;
    accounts = users;
    status.textContent = notice;
  } catch (error) {
    if (token !== version) return;
    accounts = [];
    status.textContent = error.message;
  } finally {
    if (token === version) {
      busy = false;
      filterAdmins();
    }
  }
}
