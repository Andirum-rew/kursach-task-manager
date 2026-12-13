#pragma once

#include "task.h"
#include <string>
#include <vector>

// Линейный поиск задач по части названия без учёта регистра.
std::vector<Task> searchTasksByName(
    const std::vector<Task>& tasks,
    const std::string& query
);

// Бинарный поиск задачи по полному названию без учёта регистра.
// ВАЖНО: вектор должен быть отсортирован по названию по возрастанию.
// Возвращает индекс найденной задачи или -1.
int binarySearchByName(
    const std::vector<Task>& sortedTasks,
    const std::string& name
);