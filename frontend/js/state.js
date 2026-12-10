// Общее состояние интерфейса.
export const state = {
  user: null,
  all: [],        // все задачи пользователя (для облака тегов, списков выбора, подсказок)
  view: 'tasks',
  filters: {
    search: '',
    searchAlgorithm: 'linear',
    status: '',
    priorityMin: '',
    priorityMax: '',
    deadlineFrom: '',
    deadlineTo: '',
    special: '',          // '', 'overdue', 'today'
    tags: [],
    tagMatch: 'all',
    sortBy: 'id',
    sortOrder: 'asc',
    sortAlgorithm: 'quick',
  },
};

// Перезагрузка данных после любого изменения. Функцию подставляет app.js.
let refreshImpl = async () => {};
export const setRefresh = (fn) => { refreshImpl = fn; };
export const refresh = () => refreshImpl();

let switchImpl = () => {};
export const setSwitchView = (fn) => { switchImpl = fn; };
export const switchView = (name) => switchImpl(name);
