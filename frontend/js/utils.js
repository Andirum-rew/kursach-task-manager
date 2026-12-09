'use strict';
const $ = (id) => document.getElementById(id);
function element(tag, text, className) {
  const node = document.createElement(tag);
  if (text != null) node.textContent = text;
  if (className) node.className = className;
  return node;
}
function button(text, action, className) {
  const node = element('button', text, className);
  node.type = 'button';
  node.addEventListener('click', action);
  return node;
}
function message(node, text = '', error = false) {
  node.textContent = text;
  node.hidden = !text;
  node.dataset.error = error;
}
function errorText(error) {
  return error.code ? `${error.message} (${error.code})` : error.message;
}
async function busy(control, operation, onError) {
  control.disabled = true;
  try {
    await operation();
  } catch (error) {
    onError(errorText(error));
  } finally {
    control.disabled = false;
  }
}
function today() {
  const now = new Date();
  return [now.getFullYear(), now.getMonth() + 1, now.getDate()].map(n => String(n).padStart(2, '0')).join('-');
}
function validDate(value) {
  const date = new Date(`${value}T00:00:00Z`);
  return /^\d{4}-\d{2}-\d{2}$/.test(value) && !Number.isNaN(+date) && date.toISOString().slice(0, 10) === value;
}
