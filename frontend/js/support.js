import { support } from './api.js';
import { state } from './state.js';
import { $ } from './utils.js';

import { supportTagLabel } from './support-tags.js';

const auditLabels = {
  create: 'Обращение создано',
  reply: 'Отправлен ответ',
  retag: 'Изменена категория',
  tag: 'Изменена категория',
};

let version = 0;
let timer;

function badge(count) {
  const el = $('support-badge');
  el.hidden = !count;
  el.textContent = count || '';
  el.setAttribute('aria-label', `Без ответа: ${count}`);
}

export function watchSupport(user) {
  version++;
  clearInterval(timer);
  badge(0);
  $('support-tickets').replaceChildren();
  $('support-form').reset();
  $('support-form').hidden = true;
  $('support-search').value = '';
  $('support-tag-filter').replaceChildren();
  $('support-filters').hidden = true;
  $('support-no-results').hidden = true;
  $('audit-nav').hidden = user?.role !== 'owner';
  $('audit-status').textContent = '';
  $('support-audit-list').replaceChildren();
  $('support-status').textContent = '';
  if (!['owner', 'admin'].includes(user?.role)) return;
  const refresh = async () => {
    try {
      const { pending } = await support.count();
      if (state.user === user) badge(pending);
    } catch { /* следующая проверка повторит запрос */ }
  };
  refresh();
  timer = setInterval(refresh, 15000);
}

function element(tag, text) {
  const node = document.createElement(tag);
  node.textContent = text;
  return node;
}

function fillTags(select, tags, placeholder, selected = '') {
  select.replaceChildren(new Option(placeholder, ''), ...tags.map(tag => new Option(supportTagLabel(tag), tag)));
  select.value = tags.includes(selected) ? selected : '';
}

function filterTickets() {
  const query = $('support-login-filter').hidden ? '' : $('support-search').value.trim().toLowerCase();
  const tag = $('support-tag-filter').value;
  const rows = [...$('support-tickets').children];
  for (const row of rows) {
    row.hidden = !row.dataset.login.includes(query) || (!!tag && row.dataset.tag !== tag);
  }
  $('support-no-results').hidden = !rows.length || rows.some(row => !row.hidden);
}

function renderAudit(audit) {
  $('audit-status').textContent = audit.length ? '' : 'Действий пока нет.';
  $('support-audit-list').replaceChildren(...audit.map(({ actor, action, ticketId, at }) => {
    const date = new Date(at);
    const timestamp = Number.isNaN(date.getTime()) ? at : date.toLocaleString('ru-RU');
    const label = Object.hasOwn(auditLabels, action) ? auditLabels[action] : action;
    return element('li', `${timestamp} · ${actor} · ${label} · №${ticketId}`);
  }));
}

export async function loadAudit() {
  const user = state.user;
  if (user?.role !== 'owner') return;
  $('audit-status').textContent = 'Загрузка…';
  try {
    const { audit } = await support.list();
    if (state.user === user) renderAudit(audit ?? []);
  } catch (error) {
    if (state.user === user) $('audit-status').textContent = error.message;
  }
}

function retagForm(ticket, tags) {
  const form = document.createElement('form');
  form.className = 'form';
  const label = element('label', 'Изменить категорию');
  label.className = 'field';
  const select = document.createElement('select');
  select.required = true;
  fillTags(select, tags, 'Выберите категорию', ticket.tag);
  label.append(select);
  const save = element('button', 'Сохранить категорию');
  save.className = 'btn';
  form.append(label, save);
  form.addEventListener('submit', event => {
    event.preventDefault();
    if (select.value !== ticket.tag) {
      sendMessage(form, () => support.retag(ticket.id, select.value), 'Категория обращения обновлена.');
    }
  });
  return form;
}

export async function renderSupport(message = '') {
  const token = ++version;
  const status = $('support-status');
  const list = $('support-tickets');
  status.textContent = 'Загрузка обращений…';
  list.replaceChildren();
  $('support-form').hidden = true;
  $('support-filters').hidden = true;
  $('support-no-results').hidden = true;

  try {
    const { tickets, staff, pending, tags, assignees } = await support.list();
    if (token !== version) return;
    badge(pending);
    const category = $('support-tag');
    const filter = $('support-tag-filter');
    fillTags(category, tags, 'Выберите категорию', category.value);
    fillTags(filter, tags, 'Все категории', filter.value);
    $('support-form').hidden = staff;
    $('support-login-filter').hidden = !staff;
    $('support-filters').hidden = !tickets.length;

    status.textContent = message || (tickets.length ? '' : 'Обращений пока нет.');
    for (const ticket of tickets) {
      const row = document.createElement('article');
      row.className = 'support-ticket';
      row.dataset.login = ticket.login.toLowerCase();
      row.dataset.tag = ticket.tag ?? '';
      row.append(element('h2', `№${ticket.id} · ${ticket.login} · ${supportTagLabel(ticket.tag)}`), element('p', ticket.text));
      if (staff) {
        row.append(retagForm(ticket, tags));
        row.append(element('p', `Ответственный: ${ticket.assignee || 'не назначен'}`));
        if (Array.isArray(assignees)) {
          const assignment = document.createElement('form');
          assignment.className = 'form';
          const label = element('label', 'Назначить администратора');
          label.className = 'field';
          const select = document.createElement('select');
          select.append(new Option('Без ответственного', '0'));
          for (const admin of assignees.filter(admin => admin.tags.includes(ticket.tag))) {
            select.append(new Option(admin.login, String(admin.id)));
          }
          select.value = String(ticket.assignedTo || 0);
          label.append(select);
          const save = element('button', 'Сохранить назначение');
          save.className = 'btn';
          assignment.append(label, save);
          assignment.addEventListener('submit', async event => {
            event.preventDefault();
            await sendMessage(assignment, () => support.assign(ticket.id, Number(select.value)), 'Назначение обновлено.');
          });
          row.append(assignment);
        }
      }
      if (ticket.reply) {
        row.append(element('strong', 'Ответ поддержки'), element('p', ticket.reply));
      } else if (!staff) {
        row.append(element('strong', 'Ожидает ответа'));
      }
      if (staff) {
        const form = document.createElement('form');
        form.className = 'form';
        const label = element('label', 'Ответ пользователю');
        label.className = 'field';
        const input = document.createElement('textarea');
        input.required = true;
        input.maxLength = 2000;
        input.rows = 3;
        label.append(input);
        const submit = element('button', 'Ответить');
        submit.className = 'btn btn-primary';
        form.append(label, submit);
        form.addEventListener('submit', async event => {
          event.preventDefault();
          await sendMessage(form, () => support.reply(ticket.id, input.value.trim()), 'Ответ отправлен.');
        });
        row.append(form);
      }
      list.append(row);
    }
    filterTickets();
  } catch (error) {
    if (token === version) status.textContent = error.message;
  }
}

async function sendMessage(form, send, message) {
  const user = state.user;
  const button = form.querySelector('button');
  button.disabled = true;
  try {
    await send();
    form.reset();
    if (state.user === user && state.view === 'support') await renderSupport(message);
  } catch (error) {
    if (state.user === user) $('support-status').textContent = error.message;
  } finally {
    button.disabled = false;
  }
}

export function initSupport() {
  $('support-refresh').addEventListener('click', () => renderSupport());
  $('support-search').addEventListener('input', filterTickets);
  $('support-tag-filter').addEventListener('change', filterTickets);
  $('support-form').addEventListener('submit', event => {
    event.preventDefault();
    sendMessage(event.currentTarget, () => support.send($('support-text').value.trim(), $('support-tag').value), 'Обращение отправлено.');
  });
}
