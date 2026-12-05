'use strict';
const filters = $('filters');
const selectedTags = new Set();
let filterTimer;
function taskQuery() {
  const query = Object.fromEntries([...new FormData(filters)].filter(([, value]) => value !== ''));
  if (query.q) query.q = query.q.trim();
  query.tags = [...selectedTags];
  return query;
}
function toggleTag(tag) {
  if (!selectedTags.delete(tag)) selectedTags.add(tag);
  applyFilters();
}
function applyFilters() {
  clearTimeout(filterTimer);
  $('search-hint').hidden = filters.elements.searchAlgorithm.value !== 'binary';
  renderTags();
  loadVisible();
}
filters.addEventListener('submit', event => { event.preventDefault(); applyFilters(); });
filters.addEventListener('change', applyFilters);
filters.elements.q.addEventListener('input', () => {
  clearTimeout(filterTimer);
  filterTimer = setTimeout(applyFilters, 180);
});
filters.addEventListener('reset', () => {
  selectedTags.clear();
  setTimeout(applyFilters, 0);
});
