export const supportTagLabels = {
  account: 'Аккаунт',
  tasks: 'Задачи',
  bug: 'Ошибка',
  other: 'Другое',
};

export function supportTagLabel(tag) {
  return Object.hasOwn(supportTagLabels, tag) ? supportTagLabels[tag] : 'Без категории';
}
