/*
#include "search.h"

#include <cctype>

// Приводит строку к нижнему регистру.
static std::string toLowerCase(const std::string& text) {
    std::string result = text;

    for (char& ch : result) {
        ch = static_cast<char>(
            std::tolower(static_cast<unsigned char>(ch))
        );
    }

    return result;
}

// Поиск по части названия без учёта регистра.
std::vector<Task> searchTasksByName(
    const std::vector<Task>& tasks,
    const std::string& query
) {
    std::vector<Task> result;

    // Пустой запрос не должен возвращать все задачи.
    if (query.empty()) {
        return result;
    }

    std::string searchQuery = toLowerCase(query);

    for (const Task& task : tasks) {
        std::string taskName = toLowerCase(task.name);

        if (taskName.find(searchQuery) != std::string::npos) {
            result.push_back(task);
        }
    }

    return result;
}


// Бинарный поиск задачи по полному названию.
// Вектор должен быть заранее отсортирован по названию.
int binarySearchByName(
    const std::vector<Task>& sortedTasks,
    const std::string& name
) {
    // Пустое название не ищем.
    if (name.empty()) {
        return -1;
    }

    // Приводим искомое название к нижнему регистру.
    std::string searchName = toLowerCase(name);

    int left = 0;
    int right = static_cast<int>(sortedTasks.size()) - 1;

    while (left <= right) {
        int middle = left + (right - left) / 2;

        // Получаем название задачи в нижнем регистре.
        std::string currentName =
            toLowerCase(sortedTasks[middle].name);

        if (currentName == searchName) {
            return middle;
        }

        if (currentName < searchName) {
            left = middle + 1;
        }
        else {
            right = middle - 1;
        }
    }

    return -1;
}

*/


#include "search.h"

#include "text_utils.h"

// Поиск по части названия без учёта регистра.
std::vector<Task> searchTasksByName(
    const std::vector<Task>& tasks,
    const std::string& query
) {
    std::vector<Task> result;

    // Пустой запрос не должен возвращать все задачи.
    if (query.empty()) {
        return result;
    }

    const std::string searchQuery = toLowerUtf8(query);

    for (const Task& task : tasks) {
        if (toLowerUtf8(task.name).find(searchQuery) != std::string::npos) {
            result.push_back(task);
        }
    }

    return result;
}


// Бинарный поиск задачи по полному названию.
// Вектор должен быть заранее отсортирован по названию.
int binarySearchByName(
    const std::vector<Task>& sortedTasks,
    const std::string& name
) {
    // Пустое название не ищем.
    if (name.empty()) {
        return -1;
    }

    int left = 0;
    int right = static_cast<int>(sortedTasks.size()) - 1;

    while (left <= right) {
        int middle = left + (right - left) / 2;

        // Сравнение без копирования строк и тем же правилом,
        // что использует сортировка по названию (compareNoCase).
        int cmp = compareNoCase(sortedTasks[middle].name, name);

        if (cmp == 0) {
            return middle;
        }

        if (cmp < 0) {
            left = middle + 1;
        }
        else {
            right = middle - 1;
        }
    }

    return -1;
}