'use strict';
window.mockTaskApi = (() => {
  const key = 'kureva.frontend.v1';
  function fail(message, code = 'VALIDATION_ERROR') { throw Object.assign(new Error(message), { code }); }
  function read() {
    try {
      const saved = JSON.parse(localStorage.getItem(key));
      if (saved && Array.isArray(saved.tasks) && Array.isArray(saved.links)) return saved;
      const old = JSON.parse(localStorage.getItem('tasks'));
      return { tasks: Array.isArray(old) ? old.filter(t => t && typeof t.name === 'string').map(t => ({ ...t, tags: t.tags || [] })) : [], links: [] };
    } catch { return { tasks: [], links: [] }; }
  }
  function save(db) { localStorage.setItem(key, JSON.stringify(db)); }
  function fields(task) {
    const name = typeof task?.name === 'string' ? task.name.trim() : '';
    if (!name) fail('Название не может быть пустым.');
    const priority = task.priority;
    if (!Number.isInteger(priority) || priority < 1 || priority > 5) fail('Приоритет должен быть от 1 до 5.');
    const deadline = task.deadline;
    if (typeof deadline !== 'string' || !validDate(deadline)) fail('Некорректная дата дедлайна.');
    const status = task.status ?? false;
    if (typeof status !== 'boolean') fail('Статус должен быть true или false.');
    const raw = task.tags ?? [];
    if (!Array.isArray(raw) || raw.some(tag => typeof tag !== 'string' || !tag.trim())) fail('Теги должны быть непустыми строками.');
    const tags = raw.map(tag => tag.trim());
    if (new Set(tags).size !== tags.length) fail('Теги не должны повторяться.');
    return { name, priority, deadline, status, tags };
  }
  const find = (db, id) => db.tasks.findIndex(t => String(t.id) === String(id));
  const nextId = db => db.tasks.reduce((max, task) => Math.max(max, Number(task.id) || 0), 0) + 1;
  const compareText = (a, b) => a.localeCompare(b, 'ru') || (a < b ? -1 : a > b ? 1 : 0);
  function sort(items, compare, algorithm) {
    if (algorithm === 'insertion') {
      const result = [];
      for (const item of items) {
        let i = result.length;
        while (i > 0 && compare(item, result[i - 1]) < 0) { result[i] = result[i - 1]; i--; }
        result[i] = item;
      }
      return result;
    }
    if (items.length < 2) return items;
    const middle = items.length >> 1;
    if (algorithm === 'merge') {
      const left = sort(items.slice(0, middle), compare, algorithm), right = sort(items.slice(middle), compare, algorithm);
      let i = 0, j = 0;
      const out = [];
      while (i < left.length && j < right.length) out.push(compare(left[i], right[j]) <= 0 ? left[i++] : right[j++]);
      return out.concat(left.slice(i), right.slice(j));
    }
    const low = [], same = [], high = [];
    for (const item of items) {
      const order = compare(item, items[middle]);
      (order < 0 ? low : order > 0 ? high : same).push(item);
    }
    return sort(low, compare, algorithm).concat(same, sort(high, compare, algorithm));
  }
  const timed = (result, start) => Object.assign(result, { elapsedMs: performance.now() - start });
  const rank = (a, b) => a.priority - b.priority || compareText(a.deadline, b.deadline) || compareText(String(a.id), String(b.id));
  function csvRows(text) {
    const rows = [];
    let row = [], value = '', quoted = false, closed = false;
    const field = () => { row.push(value); value = ''; closed = false; };
    const line = () => { field(); if (row.some(Boolean)) rows.push(row); row = []; };
    for (let i = 0; i < text.length; i++) {
      const c = text[i];
      if (quoted) {
        if (c === '"' && text[i + 1] === '"') { value += c; i++; }
        else if (c === '"') { quoted = false; closed = true; }
        else value += c;
      } else if (c === ',') field();
      else if (c === '\r' || c === '\n') { if (c === '\r' && text[i + 1] === '\n') i++; line(); }
      else if (c === '"' && !value && !closed) quoted = true;
      else if (c === '"' || closed) fail('Неверные кавычки в CSV.');
      else value += c;
    }
    if (quoted) fail('В CSV не закрыты кавычки.');
    line();
    const header = rows.shift()?.map(value => value.trim()) || [];
    if (new Set(header).size !== header.length || !['name', 'priority', 'deadline'].every(k => header.includes(k))) fail('CSV должен содержать заголовки name, priority и deadline.');
    return rows.map((cells, i) => {
      if (cells.length !== header.length) fail(`Строка ${i + 2}: неверное количество полей.`);
      const task = Object.fromEntries(header.map((k, j) => [k, cells[j]]));
      const status = (task.status || '').trim().toLowerCase();
      if (!['', '0', '1', 'true', 'false'].includes(status)) fail(`Строка ${i + 2}: неверный статус.`);
      return { name: task.name, priority: Number(task.priority), deadline: task.deadline.trim(), status: status === '1' || status === 'true', tags: task.tags ? task.tags.split('|') : [] };
    });
  }
  return {
    async list(q = {}) {
      const start = performance.now();
      let tasks = read().tasks;
      if (q.q) {
        const term = q.q.toLocaleLowerCase('ru');
        const name = t => t.name.toLocaleLowerCase('ru');
        if (q.searchAlgorithm === 'binary') {
          tasks = sort(tasks, (a, b) => compareText(name(a), name(b)), 'merge');
          let low = 0, high = tasks.length;
          while (low < high) { const mid = (low + high) >> 1; if (compareText(name(tasks[mid]), term) < 0) low = mid + 1; else high = mid; }
          let end = low;
          while (end < tasks.length && name(tasks[end]) === term) end++;
          tasks = tasks.slice(low, end);
        } else tasks = tasks.filter(task => name(task).includes(term));
      }
      const tags = q.tags || [];
      tasks = tasks.filter(t => (!q.status || t.status === (q.status === 'true')) && (!q.priorityMin || t.priority >= +q.priorityMin) && (!q.priorityMax || t.priority <= +q.priorityMax) && (!q.deadlineFrom || t.deadline >= q.deadlineFrom) && (!q.deadlineTo || t.deadline <= q.deadlineTo) && (!tags.length || tags[q.tagMatch === 'any' ? 'some' : 'every'](tag => t.tags.includes(tag))));
      const compare = q.sortBy === 'name' ? (a,b) => compareText(a.name, b.name) : q.sortBy === 'deadline' ? (a,b) => compareText(a.deadline, b.deadline) : (a,b) => a.priority - b.priority;
      return timed(sort(tasks, (a,b) => (compare(a,b) || rank(a,b)) * (q.order === 'desc' ? -1 : 1), q.sortAlgorithm), start);
    },
    async create(task) { const db = read(); const created = { ...fields(task), id: nextId(db) }; db.tasks.push(created); save(db); return created; },
    async update(id, task) { const db = read(); const i = find(db, id); if (i < 0) fail('Задача не найдена.', 'NOT_FOUND'); db.tasks[i] = { ...fields(task), id: db.tasks[i].id }; save(db); return db.tasks[i]; },
    async remove(id) { const db = read(); const i = find(db, id); if (i < 0) fail('Задача не найдена.', 'NOT_FOUND'); const [task] = db.tasks.splice(i, 1); db.links = db.links.filter(link => link.taskId !== task.id && link.dependsOn !== task.id); save(db); },
    async dependencies() { return read().links; },
    async link(taskId, dependsOn) {
      const db = read();
      if (find(db, taskId) < 0 || find(db, dependsOn) < 0) fail('Задача не найдена.', 'NOT_FOUND');
      if (taskId === dependsOn) fail('Задача не может зависеть от самой себя.', 'CONFLICT');
      if (db.links.some(l => l.taskId === taskId && l.dependsOn === dependsOn)) fail('Такая связь уже существует.', 'CONFLICT');
      const pending = [dependsOn], seen = new Set();
      while (pending.length) {
        const id = pending.pop();
        if (id === taskId) fail('Эта связь создаёт цикл.', 'CONFLICT');
        if (seen.has(id)) continue;
        seen.add(id);
        for (const link of db.links) if (link.taskId === id) pending.push(link.dependsOn);
      }
      db.links.push({ taskId, dependsOn }); save(db);
    },
    async unlink(taskId, dependsOn) { const db = read(); db.links = db.links.filter(l => l.taskId !== taskId || l.dependsOn !== dependsOn); save(db); },
    async recommendations() {
      const db = read(), done = new Set(db.tasks.filter(t => t.status).map(t => t.id));
      const remaining = sort(db.tasks.filter(t => !t.status), rank, 'merge'), result = [];
      while (remaining.length) {
        const i = remaining.findIndex(t => db.links.every(l => l.taskId !== t.id || done.has(l.dependsOn)));
        if (i < 0) fail('Не удалось определить порядок: проверьте связи.', 'CONFLICT');
        const [task] = remaining.splice(i, 1); result.push(task); done.add(task.id);
      }
      return result;
    },
    async top(n, method) {
      if (!Number.isSafeInteger(n) || n < 1) fail('Количество должно быть положительным целым числом.');
      const start = performance.now(), tasks = read().tasks;
      if (method !== 'bst') return timed(sort(tasks, rank, 'quick').slice(0, n), start);
      const root = {};
      for (const task of tasks) {
        let node = root;
        while (node.task) { const side = rank(task, node.task) < 0 ? 'left' : 'right'; node = (node[side] ??= {}); }
        node.task = task;
      }
      const result = [], stack = [];
      let node = root;
      while ((node?.task || stack.length) && result.length < n) {
        while (node?.task) { stack.push(node); node = node.left; }
        node = stack.pop(); result.push(node.task); node = node.right;
      }
      return timed(result, start);
    },
    async importFile(file, format) {
      const text = (await file.text()).replace(/^\uFEFF/, '');
      let rows;
      if (format === 'csv') rows = csvRows(text);
      else if (format === 'json') {
        try { rows = JSON.parse(text); } catch { fail('Не удалось разобрать JSON.'); }
        if (!Array.isArray(rows)) fail('JSON должен содержать массив задач.');
      } else fail('Формат файла не поддерживается.');
      if (!rows.length) fail('В файле нет задач.');
      const tasks = rows.map((task, i) => { try { return fields(task); } catch (error) { fail(`Запись ${i + 1}: ${error.message}`); } });
      const db = read(); let id = nextId(db);
      db.tasks = db.tasks.concat(tasks.map(task => ({ ...task, id: id++ }))); save(db);
      return { added: tasks.length };
    }
  };
})();
