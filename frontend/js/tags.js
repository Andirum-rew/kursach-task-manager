'use strict';
const categories = TASK_CONFIG.categories;
function tagChip(tag, action, suffix = '', pressed = selectedTags.has(tag)) {
  const meta = Object.hasOwn(categories, tag) ? categories[tag] : null;
  const node = button(`${meta ? `${meta.icon} ` : ''}${tag}${suffix}`, action, 'chip');
  if (meta) node.style.setProperty('--chip', meta.color);
  if (pressed != null) node.setAttribute('aria-pressed', pressed);
  return node;
}
function renderTags() {
  const counts = new Map();
  for (const task of allTasks) for (const tag of task.tags || []) counts.set(tag, (counts.get(tag) || 0) + 1);
  const all = button('Все', () => { selectedTags.clear(); applyFilters(); }, 'chip');
  all.setAttribute('aria-pressed', !selectedTags.size);
  $('categories').replaceChildren(all, ...Object.keys(categories).map(tag => tagChip(tag, () => {
    selectedTags.clear(); selectedTags.add(tag); applyFilters();
  })));
  $('active-tags').replaceChildren(...[...selectedTags].map(tag => tagChip(tag, () => toggleTag(tag), ' ×')));
  const sorted = [...counts.keys()].sort((a, b) => a.localeCompare(b, 'ru'));
  $('tag-cloud').replaceChildren(...(sorted.length ? sorted.map(tag => tagChip(tag, () => toggleTag(tag), ` · ${counts.get(tag)}`)) : [element('p', 'Тегов пока нет.', 'muted')]));
  $('tag-options').replaceChildren(...sorted.map(tag => { const option = element('option'); option.value = tag; return option; }));
}
