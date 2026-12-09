// api.js — доступ к данным: сейчас локально (mock), готов к HTTP API Role B.
window.TM = window.TM || {};

TM.api = (function () {
  const API_URL = 'http://localhost:8080';
  const USE_REMOTE = false; // false — локальный режим, true — запросы к серверу
  const STORAGE_KEY = 'tasks';
  const SEED_FLAG = 'tm.seeded.v1';

  function uid() {
    if (window.crypto && typeof crypto.randomUUID === 'function') return crypto.randomUUID();
    return Date.now().toString(36) + '-' + Math.random().toString(36).slice(2, 8);
  }

  function normalize(t) {
    return {
      id: String(t.id != null ? t.id : uid()),
      name: String(t.name || '').trim(),
      priority: Math.min(5, Math.max(1, Number(t.priority) || 3)),
      status: Boolean(t.status),
      deadline: t.deadline ? String(t.deadline) : '',
      tags: Array.isArray(t.tags) ? [...new Set(t.tags.filter(tag => typeof tag === 'string').map(tag => tag.trim()).filter(Boolean))] : []
    };
  }

  function load() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      const parsed = raw ? JSON.parse(raw) : [];
      if (!Array.isArray(parsed)) return [];
      return parsed.map(normalize).filter(function (t) { return t.name; });
    } catch (e) { return []; }
  }

  function save(list) {
    try { localStorage.setItem(STORAGE_KEY, JSON.stringify(list)); } catch (e) {}
  }

  function iso(d) {
    return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0');
  }

  // Наполняет примерами из ТЗ только при первом запуске (пустое хранилище).
  function seedIfNeeded() {
    try {
      if (localStorage.getItem(SEED_FLAG)) return;
      if (load().length === 0) {
        const now = new Date();
        const days = function (n) { const d = new Date(now); d.setDate(now.getDate() + n); return iso(d); };
        save([
          { id: uid(), name: 'Сдать курсовой проект', priority: 1, status: true, deadline: days(2) },
          { id: uid(), name: 'Сделать лабораторную работу', priority: 2, status: false, deadline: days(5) },
          { id: uid(), name: 'Подготовиться к контрольной', priority: 3, status: false, deadline: days(9) }
        ]);
      }
      localStorage.setItem(SEED_FLAG, '1');
    } catch (e) {}
  }

  // Заготовка реальных HTTP-запросов (контракт Role B).
  async function request(path, options) {
    const res = await fetch(API_URL + path, Object.assign({ headers: { 'Content-Type': 'application/json' } }, options || {}));
    if (!res.ok) throw new Error('HTTP ' + res.status);
    return res.status === 204 ? null : res.json();
  }

  async function getTasks() {
    if (USE_REMOTE) return request('/tasks');
    seedIfNeeded();
    return load();
  }

  async function createTask(data) {
    if (USE_REMOTE) return request('/tasks', { method: 'POST', body: JSON.stringify(data) });
    const list = load();
    const task = normalize(Object.assign({ id: uid(), priority: 3, status: false, deadline: '' }, data || {}));
    list.push(task);
    save(list);
    return task;
  }

  async function updateTask(id, patch) {
    if (USE_REMOTE) return request('/tasks/' + encodeURIComponent(id), { method: 'PUT', body: JSON.stringify(patch) });
    const list = load();
    const i = list.findIndex(function (t) { return t.id === id; });
    if (i < 0) return null;
    list[i] = normalize(Object.assign({}, list[i], patch || {}));
    save(list);
    return list[i];
  }

  async function deleteTask(id) {
    if (USE_REMOTE) return request('/tasks/' + encodeURIComponent(id), { method: 'DELETE' });
    const list = load();
    save(list.filter(function (t) { return t.id !== id; }));
    return true;
  }

  return {
    API_URL: API_URL,
    USE_REMOTE: USE_REMOTE,
    getTasks: getTasks,
    createTask: createTask,
    updateTask: updateTask,
    deleteTask: deleteTask
  };
})();
