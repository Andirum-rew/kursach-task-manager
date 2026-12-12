// Поиск, фильтры и сортировка: связь элементов формы с состоянием и разбор в параметры запроса.
import { state, refresh } from './state.js';
import { $, debounce } from './utils.js';

const controls = {
  search: 'search',
  searchAlgorithm: 'search-algo',
  status: 'f-status',
  priorityMin: 'f-pmin',
  priorityMax: 'f-pmax',
  deadlineFrom: 'f-from',
  deadlineTo: 'f-to',
  special: 'f-special',
  sortBy: 's-by',
  sortOrder: 's-order',
  sortAlgorithm: 's-algo',
};

const DEFAULTS = { ...state.filters, tags: [] };

// Проверка полей до запроса. Возвращает текст ошибки или ''.
export function validateFilters() {
  const f = state.filters;
  if (f.deadlineFrom && f.deadlineTo && f.deadlineFrom > f.deadlineTo) {
    return 'Начало срока не может быть позже его конца.';
  }
  if (f.priorityMin && f.priorityMax && Number(f.priorityMin) > Number(f.priorityMax)) {
    return 'Приоритет «от» не может быть больше приоритета «до».';
  }
  return '';
}

// Параметры для GET /api/tasks. Пустые значения клиент не отправляет.
export function updateSortAccess(user) {
  const allowed = ['owner', 'admin'].includes(user?.role);
  for (const key of ['sortBy', 'sortOrder', 'sortAlgorithm']) {
    const control = $(controls[key]);
    control.closest('label').hidden = !allowed;
    control.disabled = !allowed;
  }
}

export function buildQuery() {
  const f = state.filters;
  const search = f.search.trim();
  const customSort = ['owner', 'admin'].includes(state.user?.role);
  return {
    search: search || undefined,
    searchAlgorithm: search ? f.searchAlgorithm : undefined,
    status: f.status || undefined,
    priorityMin: f.priorityMin || undefined,
    priorityMax: f.priorityMax || undefined,
    deadlineFrom: f.deadlineFrom || undefined,
    deadlineTo: f.deadlineTo || undefined,
    overdue: f.special === 'overdue' ? 'true' : undefined,
    dueToday: f.special === 'today' ? 'true' : undefined,
    tags: f.tags.length ? f.tags : undefined,
    tagMatch: f.tags.length > 1 ? f.tagMatch : undefined,
    sortBy: customSort ? f.sortBy : undefined,
    sortOrder: customSort ? f.sortOrder : undefined,
    sortAlgorithm: customSort ? f.sortAlgorithm : undefined,
  };
}

export function hasActiveFilters() {
  const f = state.filters;
  return Boolean(f.search.trim() || f.status || f.priorityMin || f.priorityMax || f.deadlineFrom || f.deadlineTo ||
    f.special || f.tags.length);
}

function writeControls() {
  for (const [key, id] of Object.entries(controls)) $(id).value = state.filters[key];
}

export function resetFilters() {
  Object.assign(state.filters, DEFAULTS, { tags: [] });
  writeControls();
  refresh();
}

export function initFilters() {
  const onChange = () => {
    for (const [key, id] of Object.entries(controls)) state.filters[key] = $(id).value;
    refresh();
  };
  const onType = debounce(onChange, 250);
  for (const [key, id] of Object.entries(controls)) {
    $(id).addEventListener(key === 'search' ? 'input' : 'change', key === 'search' ? onType : onChange);
  }
  $('reset-filters').addEventListener('click', resetFilters);
  writeControls();
}
