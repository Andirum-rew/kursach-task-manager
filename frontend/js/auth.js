// Вход и регистрация.
import * as api from './api.js';
import { $ } from './utils.js';

let mode = 'login';

function setMode(next) {
  mode = next;
  const register = mode === 'register';
  $('auth-toggle').textContent = register ? 'Уже есть аккаунт? К форме входа' : 'Зарегистрироваться';
  $('auth-submit').textContent = register ? 'Создать аккаунт' : 'Войти';
  $('auth-password2-row').hidden = !register;
  $('auth-password').autocomplete = register ? 'new-password' : 'current-password';
  $('auth-hint').textContent = register
    ? 'Пароль должен содержать 8–32 символа и не совпадать с логином.'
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
  $('auth-toggle').addEventListener('click', () => {
    setMode(mode === 'login' ? 'register' : 'login');
    $('auth-login').focus();
  });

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
