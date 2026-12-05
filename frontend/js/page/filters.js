// filters.js — поиск, фильтрация и сортировка.
window.TM = window.TM || {};

TM.filters = (function () {
  const DEFAULTS = { search: '', status: 'all', priority: 'all', sort: 'deadline-asc' };

  function compare(sort) {
    switch (sort) {
      case 'deadline-asc':  return function (a, b) { return (a.deadline || '9999-12-31').localeCompare(b.deadline || '9999-12-31') || (a.priority - b.priority) || a.name.localeCompare(b.name, 'ru'); };
      case 'deadline-desc': return function (a, b) { return (b.deadline || '').localeCompare(a.deadline || '') || (a.priority - b.priority) || a.name.localeCompare(b.name, 'ru'); };
      case 'priority-asc':  return function (a, b) { return (a.priority - b.priority) || (a.deadline || '9999-12-31').localeCompare(b.deadline || '9999-12-31'); };
      case 'priority-desc': return function (a, b) { return (b.priority - a.priority) || (a.deadline || '9999-12-31').localeCompare(b.deadline || '9999-12-31'); };
      case 'name-asc':      return function (a, b) { return a.name.localeCompare(b.name, 'ru'); };
      case 'name-desc':     return function (a, b) { return b.name.localeCompare(a.name, 'ru'); };
      default:              return function (a, b) { return 0; };
    }
  }

  function apply(tasks, f) {
    const filter = Object.assign({}, DEFAULTS, f || {});
    const q = filter.search.trim().toLowerCase();
    return tasks.filter(function (t) {
      if (filter.status !== 'all' && String(t.status) !== filter.status) return false;
      if (filter.priority !== 'all' && Number(t.priority) !== Number(filter.priority)) return false;
      if (filter.deadlineFrom && (!t.deadline || t.deadline < filter.deadlineFrom)) return false;
      if (filter.deadlineTo && (!t.deadline || t.deadline > filter.deadlineTo)) return false;
      const tags = filter.tags || [];
      if (tags.length && !tags[filter.tagMatch === 'any' ? 'some' : 'every'](tag => (t.tags || []).includes(tag))) return false;
      if (q && t.name.toLowerCase().indexOf(q) === -1) return false;
      return true;
    }).sort(compare(filter.sort));
  }

  return { DEFAULTS: DEFAULTS, apply: apply };
})();
