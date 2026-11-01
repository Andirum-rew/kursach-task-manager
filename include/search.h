#pragma once

#include "task.h"
#include <string>
#include <vector>

// Линейный поиск задачи по ID.
// Возвращает индекс задачи или -1, если задача не найдена.
int linearSearchById(
    const std::vector<Task>& tasks,
    int id
);

// Бинарный поиск задачи по ID.
// ВАЖНО: вектор должен быть отсортирован по ID по возрастанию.
int binarySearchById(
    const std::vector<Task>& tasks,
    int id
);

// Поиск задач по части названия без учёта регистра.
std::vector<Task> searchTasksByName(
    const std::vector<Task>& tasks,
    const std::string& query
);