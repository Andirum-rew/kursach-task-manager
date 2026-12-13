// Все запросы к серверу. Остальные модули ходят в API только через этот файл.
import { API_BASE } from './config.js';

export class ApiError extends Error {
  constructor(status, code, message) {
    super(message);
    this.status = status;
    this.code = code;
  }
}

function queryString(query) {
  const params = new URLSearchParams();
  for (const [key, value] of Object.entries(query || {})) {
    if (value === undefined || value === null || value === '') continue;
    if (Array.isArray(value)) value.forEach((v) => params.append(key, v)); // tags=Книги&tags=Учёба
    else params.append(key, String(value));
  }
  const text = params.toString();
  return text ? `?${text}` : '';
}

// Возвращает { data, elapsed }, где elapsed — время работы алгоритма на сервере в микросекундах.
async function request(method, path, { query, body, form, silent401 } = {}) {
  const init = { method, credentials: 'same-origin', headers: {} };
  if (form) {
    init.body = form; // multipart: заголовок с границей браузер поставит сам
  } else if (body !== undefined) {
    init.headers['Content-Type'] = 'application/json';
    init.body = JSON.stringify(body);
  } else if (method === 'PATCH' || method === 'POST' || method === 'PUT') {
    // Пустое тело заставляет браузер отправить Content-Length, без него PATCH мог зависать.
    init.headers['Content-Type'] = 'application/json';
    init.body = '{}';
  }

  let res;
  try {
    res = await fetch(API_BASE + path + queryString(query), init);
  } catch {
    throw new ApiError(0, 'NETWORK', 'Нет связи с сервером. Проверьте, что он запущен.');
  }

  const text = await res.text();
  let data = null;
  if (text) {
    try { data = JSON.parse(text); } catch { data = null; }
  }

  if (!res.ok) {
    const err = (data && data.error) || {};
    if (res.status === 401 && !silent401) window.dispatchEvent(new CustomEvent('tm:unauthorized'));
    throw new ApiError(res.status, err.code || 'ERROR', err.message || `Ошибка сервера (${res.status})`);
  }

  const header = res.headers.get('X-Elapsed-Microseconds');
  return { data, elapsed: header === null ? NaN : Number(header) };
}

const json = async (promise) => (await promise).data;

export const auth = {
  me: () => json(request('GET', '/api/auth/me', { silent401: true })),
  login: (login, password) => json(request('POST', '/api/auth/login', { body: { login, password }, silent401: true })),
  register: (login, password) => json(request('POST', '/api/auth/register', { body: { login, password }, silent401: true })),
  logout: () => request('POST', '/api/auth/logout', { silent401: true }),
  update: (body) => request('PATCH', '/api/auth/me', { body }),
};

export const admin = {
  setBlocked: (id, blocked, comment = '') => request('PUT', `/api/admin/users/${id}/blocked`, { body: { blocked, comment } }),
  users: () => json(request('GET', '/api/admin/users')),
  grant: (id) => request('PUT', `/api/admin/users/${id}/admin`),
  revoke: (id) => request('DELETE', `/api/admin/users/${id}/admin`),
  supportTags: (id, tags) => request('PUT', `/api/admin/users/${id}/support-tags`, { body: { tags } }),
  supportNotifications: (id, enabled) => request('PUT', `/api/admin/users/${id}/support`, { body: { enabled } }),
};

export const analytics = {
  get: (measure = false) => json(request('GET', '/api/analytics', { query: measure ? { measure: 1 } : {} })),
  set: (id, enabled) => request('PUT', `/api/admin/users/${id}/analytics`, { body: { enabled } }),
};

export const support = {
  list: () => json(request('GET', '/api/support')),
  count: () => json(request('GET', '/api/support', { query: { count: 1 }, silent401: true })),
  send: (text, tag) => request('POST', '/api/support', { body: { text, tag } }),
  retag: (id, tag) => request('PUT', `/api/support/${id}/tag`, { body: { tag } }),
  reply: (id, text) => request('PUT', `/api/support/${id}/reply`, { body: { text } }),
  assign: (id, adminId) => request('PUT', `/api/support/${id}/assignee`, { body: { adminId } }),
};

export const tasks = {
  list: (query) => request('GET', '/api/tasks', { query }),
  create: (task) => json(request('POST', '/api/tasks', { body: task })),
  update: (id, task) => json(request('PUT', `/api/tasks/${id}`, { body: task })),
  remove: (id) => request('DELETE', `/api/tasks/${id}`),
  complete: (id) => json(request('PATCH', `/api/tasks/${id}/complete`)),
  top: (n, method) => request('GET', '/api/tasks/top', { query: { n, method } }),
  statistics: () => json(request('GET', '/api/tasks/statistics')),
  recommendations: () => json(request('GET', '/api/tasks/recommendations')),
  order: (ids) => json(request('POST', '/api/tasks/order', { body: { ids } })),
  importFile: (file, format, mode) => {
    const form = new FormData();
    form.append('file', file);
    return json(request('POST', '/api/tasks/import', { query: { format, mode }, form }));
  },
};

export const dependencies = {
  list: () => json(request('GET', '/api/dependencies')),
  addBatch: edges => json(request('POST', '/api/dependencies/batch', { body: edges })),
  add: (taskId, dependsOn) => json(request('POST', '/api/dependencies', { body: { taskId, dependsOn } })),
  remove: (taskId, dependsOn) => request('DELETE', '/api/dependencies', { query: { taskId, dependsOn } }),
};
