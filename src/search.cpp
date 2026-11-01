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


// Линейный поиск по ID.
int linearSearchById(
    const std::vector<Task>& tasks,
    int id
) {
    for (int i = 0; i < static_cast<int>(tasks.size()); i++) {
        if (tasks[i].id == id) {
            return i;
        }
    }

    return -1;
}


// Бинарный поиск по ID.
int binarySearchById(
    const std::vector<Task>& tasks,
    int id
) {
    int left = 0;
    int right = static_cast<int>(tasks.size()) - 1;

    while (left <= right) {
        int middle = left + (right - left) / 2;

        if (tasks[middle].id == id) {
            return middle;
        }

        if (tasks[middle].id < id) {
            left = middle + 1;
        }
        else {
            right = middle - 1;
        }
    }

    return -1;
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