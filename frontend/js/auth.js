// Вход и регистрация.
import * as api from './api.js';
import { $ } from './utils.js';

let mode = 'login';

function setMode(next) {
  mode = next;
  const register = mode === 'register';
  $('tab-login').setAttribute('aria-selected', String(!register));
  $('tab-register').setAttribute('aria-selected', String(register));
  $('auth-title').textContent = register ? 'Новый аккаунт' : 'Вход';
  $('auth-submit').textContent = register ? 'Создать аккаунт' : 'Войти';
  $('auth-password2-row').hidden = !register;
  $('auth-password').autocomplete = register ? 'new-password' : 'current-password';
  $('auth-hint').textContent = register
    ? 'Пароль должен быть не короче нескольких символов и не совпадать с логином. Точные правила сервер подскажет сам.'
    : 'Задачи у каждого пользователя свои: другие их не увидят.';
  showError('');
}

function showError(text) {
  const box = $('auth-error');
  box.hidden = !text;
  box.textContent = text;
}

export function showAuth(message = '') {
  $('app').hidden = true;
  $('auth').hidden = false;
  setMode('login');
  $('auth-password').value = '';
  $('auth-password2').value = '';
  if (message) showError(message);
  $('auth-login').focus();
}

export function initAuth(onSuccess) {
  $('tab-login').addEventListener('click', () => setMode('login'));
  $('tab-register').addEventListener('click', () => setMode('register'));

  $('auth-form').addEventListener('submit', async (event) => {
    event.preventDefault();
    const login = $('auth-login').value.trim();
    const password = $('auth-password').value;

    if (!login || !password) return showError('Введите логин и пароль.');
    if (mode === 'register' && password !== $('auth-password2').value) return showError('Пароли не совпадают.');

    const submit = $('auth-submit');
    submit.disabled = true;
    showError('');
    try {
      if (mode === 'register') await api.auth.register(login, password);
      const user = await api.auth.login(login, password);
      $('auth-form').reset();
      onSuccess(user);
    } catch (error) {
      showError(error.message);
    } finally {
      submit.disabled = false;
    }
  });
}
