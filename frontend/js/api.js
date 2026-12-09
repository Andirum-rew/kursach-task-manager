'use strict';
window.taskApi = (() => {
  const base = TASK_CONFIG.apiBase.replace(/\/$/, '');
  if (!base) return window.mockTaskApi;
  async function request(path, method = 'GET', body) {
    const options = { method, headers: { Accept: 'application/json' } };
    if (body instanceof FormData) options.body = body;
    else if (body !== undefined) {
      options.headers['Content-Type'] = 'application/json';
      options.body = JSON.stringify(body);
    }
    let response;
    try { response = await fetch(`${base}/api${path}`, options); }
    catch { throw new Error('Нет связи с сервером. Проверьте адрес и настройки CORS.'); }
    const text = await response.text();
    let data;
    try { data = text ? JSON.parse(text) : null; }
    catch { if (response.ok) throw new Error('Сервер вернул ответ не в формате JSON.'); }
    if (!response.ok) {
      throw Object.assign(new Error(data?.error?.message || `Сервер вернул ошибку HTTP ${response.status}.`), { code: data?.error?.code });
    }
    return data;
  }
  async function array(path, key) {
    const result = await request(path);
    const rows = Array.isArray(result) ? result : result?.[key];
    if (!Array.isArray(rows)) throw new Error('Сервер вернул данные неожиданного формата.');
    if (Number.isFinite(result.elapsedMs)) rows.elapsedMs = result.elapsedMs;
    return rows;
  }
  return {
    async list({ priorityMin, priorityMax, tags = [], tagMatch, ...query } = {}) {
      const params = new URLSearchParams();
      for (const [key, value] of Object.entries(query)) {
        if (value !== '' && value != null) params.set(key, value);
      }
      if (priorityMin && priorityMin === priorityMax) params.set('priority', priorityMin);
      const rows = await array(`/tasks${params.size ? `?${params}` : ''}`, 'tasks');
      const filtered = rows.filter(task =>
        (!priorityMin || task.priority >= Number(priorityMin)) &&
        (!priorityMax || task.priority <= Number(priorityMax)) &&
        (!tags.length || tags[tagMatch === 'any' ? 'some' : 'every'](tag => (task.tags || []).includes(tag))));
      filtered.elapsedMs = rows.elapsedMs;
      return filtered;
    },
    create: task => request('/tasks', 'POST', task),
    update: (id, task) => request(`/tasks/${encodeURIComponent(id)}`, 'PUT', task),
    remove: id => request(`/tasks/${encodeURIComponent(id)}`, 'DELETE'),
    complete: id => request(`/tasks/${encodeURIComponent(id)}/complete`, 'PATCH'),
    statistics: () => request('/tasks/statistics'),
    dependencies: () => array('/dependencies', 'dependencies'),
    link: (taskId, dependsOn) => request('/dependencies', 'POST', { taskId, dependsOn }),
    unlink: (taskId, dependsOn) => request(`/dependencies?${new URLSearchParams({ taskId, dependsOn })}`, 'DELETE'),
    recommendations: () => array('/tasks/recommendations', 'tasks'),
    top: (n, method) => array(`/tasks/top?${new URLSearchParams({ n, method })}`, 'tasks'),
    importFile(file, format) {
      const body = new FormData();
      body.append('file', file);
      return request(`/tasks/import?${new URLSearchParams({ format })}`, 'POST', body);
    }
  };
})();
