(function () {
  'use strict';
  const $ = id => document.getElementById(id);
  const accountDialog = $('account-dialog');
  const adminDialog = $('admin-dialog');
  const accountForm = $('account-form');
  const accountStatus = $('account-status');
  const adminStatus = $('admin-status');
  const adminUsers = $('admin-users');
  const roles = { owner: 'Владелец', admin: 'Администратор', user: 'Пользователь' };
  let user = null;

  async function request(path, method = 'GET', body) {
    const options = { method, headers: { Accept: 'application/json' }, cache: 'no-store' };
    if (body !== undefined) {
      options.headers['Content-Type'] = 'application/json';
      options.body = JSON.stringify(body);
    }
    const response = await fetch(`/api/${path}`, options);
    if (response.status === 204) return null;
    const data = await response.json().catch(() => null);
    if (!response.ok || !data) {
      throw Object.assign(new Error(data?.error?.message || `Ошибка сервера (${response.status}).`), { status: response.status });
    }
    return data;
  }

  function showAccount(current) {
    user = current;
    $('account-open').hidden = false;
    $('account-open').textContent = user ? 'Аккаунт' : 'Войти';
    $('admin-open').hidden = user?.role !== 'owner' && user?.role !== 'admin';
    for (const id of ['account-login-field', 'account-password-field', 'account-sign-in', 'account-register']) {
      $(id).hidden = Boolean(user);
    }
    $('account-sign-out').hidden = !user;
    accountStatus.textContent = user ? `${user.login} — ${roles[user.role]}` : '';
  }

  async function refreshAccount() {
    try {
      showAccount(await request('auth/me'));
    } catch (error) {
      if (error.status === 401) showAccount(null);
    }
  }

  $('account-open').addEventListener('click', () => {
    accountDialog.showModal();
    refreshAccount();
  });
  $('account-close').addEventListener('click', () => accountDialog.close());
  accountDialog.addEventListener('close', () => { $('account-password').value = ''; });
  accountForm.addEventListener('submit', async event => {
    event.preventDefault();
    if (user) return;
    const credentials = { login: $('account-login').value.trim(), password: $('account-password').value };
    const controls = [$('account-register'), $('account-sign-in')];
    controls.forEach(control => { control.disabled = true; });
    try {
      if (event.submitter === $('account-register')) await request('auth/register', 'POST', credentials);
      showAccount(await request('auth/login', 'POST', credentials));
      accountForm.reset();
      accountDialog.close();
    } catch (error) {
      accountStatus.textContent = error.message;
    } finally {
      controls.forEach(control => { control.disabled = false; });
    }
  });
  $('account-sign-out').addEventListener('click', async event => {
    const control = event.currentTarget;
    control.disabled = true;
    try {
      await request('auth/logout', 'POST');
      showAccount(null);
      adminUsers.replaceChildren();
      accountDialog.close();
    } catch (error) {
      accountStatus.textContent = error.message;
    } finally {
      control.disabled = false;
    }
  });

  async function loadUsers(notice = '') {
    adminStatus.textContent = 'Загрузка пользователей…';
    adminUsers.replaceChildren();
    try {
      const { users } = await request('admin/users');
      if (!adminDialog.open) return;
      for (const account of users) {
        const row = document.createElement('li');
        row.className = 'od-cluster';
        const label = document.createElement('span');
        label.textContent = `${account.login} — ${roles[account.role]}`;
        row.append(label);
        if (account.role === 'user') {
          const grant = document.createElement('button');
          grant.type = 'button';
          grant.className = 'ghost';
          grant.textContent = 'Назначить администратором';
          grant.setAttribute('aria-label', `Назначить администратора: ${account.login}`);
          grant.addEventListener('click', async () => {
            if (!window.confirm(`Назначить ${account.login} администратором?`)) return;
            const controls = [...adminUsers.querySelectorAll('button')];
            controls.forEach(control => { control.disabled = true; });
            try {
              await request(`admin/users/${account.id}/admin`, 'PUT');
              if (adminDialog.open) await loadUsers(`${account.login} теперь администратор.`);
            } catch (error) {
              adminStatus.textContent = error.message;
              if (error.status === 401 || error.status === 403) refreshAccount();
            } finally {
              controls.forEach(control => { control.disabled = false; });
            }
          });
          row.append(grant);
        }
        adminUsers.append(row);
      }
      adminStatus.textContent = notice;
    } catch (error) {
      adminStatus.textContent = error.message;
      if (error.status === 401 || error.status === 403) refreshAccount();
    }
  }

  $('admin-open').addEventListener('click', () => {
    adminDialog.showModal();
    loadUsers();
  });
  $('admin-close').addEventListener('click', () => adminDialog.close());
  adminDialog.addEventListener('close', () => adminUsers.replaceChildren());
  if (location.protocol !== 'file:') {
    refreshAccount();
    window.addEventListener('focus', refreshAccount);
  }
})();
