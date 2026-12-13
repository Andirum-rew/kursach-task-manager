
#include "search.h"

#include <iostream>
#include <string>
#include <vector>

int main() {
    std::cout << "=== SEARCH EDGE CASES TEST ===\n\n";

    int passed = 0;
    int failed = 0;

    // Вспомогательная функция для проверки результатов.
    auto check = [&](const std::string& name, bool condition) {
        if (condition) {
            std::cout << "[OK] " << name << '\n';
            ++passed;
        }
        else {
            std::cout << "[FAIL] " << name << '\n';
            ++failed;
        }
    };

    // 1. Пустой список.
    std::vector<Task> emptyTasks;

    check("Linear search in empty vector",
        searchTasksByName(emptyTasks, "C++").empty());

    check("Binary search in empty vector",
        binarySearchByName(emptyTasks, "Learn C++") == -1);

    // 2. Список из одной задачи.
    std::vector<Task> oneTask = {
        {10, "Learn C++", 1, false, "2026-12-01"}
    };

    // Линейный поиск.
    check("Linear search: one element found",
        searchTasksByName(oneTask, "C++").size() == 1);

    check("Linear search: one element missing",
        searchTasksByName(oneTask, "Python").empty());

    // Бинарный поиск.
    check("Binary search: one element found",
        binarySearchByName(oneTask, "Learn C++") == 0);

    check("Binary search: one element missing",
        binarySearchByName(oneTask, "Learn Python") == -1);

    // 3. Проверка поиска по части названия.
    std::vector<Task> tasks = {
        {1, "First task", 1, false, "2026-11-01"},
        {5, "Second task", 2, false, "2026-11-02"},
        {10, "Last task", 3, false, "2026-11-03"}
    };

    check("Linear search: first element",
        searchTasksByName(tasks, "First").size() == 1);

    check("Linear search: last element",
        searchTasksByName(tasks, "Last").size() == 1);

    check("Linear search: missing name",
        searchTasksByName(tasks, "Unknown").empty());

    // 4. Бинарный поиск.
    // ВАЖНО: список заранее отсортирован по названию.
    std::vector<Task> sortedTasks = {
        {1, "First task", 1, false, "2026-11-01"},
        {10, "Last task", 3, false, "2026-11-03"},
        {5, "Second task", 2, false, "2026-11-02"}
    };

    check("Binary search: first element",
        binarySearchByName(sortedTasks, "First task") == 0);

    check("Binary search: middle element",
        binarySearchByName(sortedTasks, "Last task") == 1);

    check("Binary search: last element",
        binarySearchByName(sortedTasks, "Second task") == 2);

    check("Binary search: missing name",
        binarySearchByName(sortedTasks, "Unknown task") == -1);

    // 5. Проверка регистра.
    check("Linear search: case-insensitive",
        searchTasksByName(tasks, "FIRST").size() == 1);

    check("Binary search: case-insensitive",
        binarySearchByName(sortedTasks, "FIRST TASK") == 0);

    // 6. Проверка пустого запроса.
    check("Linear search: empty query",
        searchTasksByName(tasks, "").empty());

    check("Binary search: empty query",
        binarySearchByName(sortedTasks, "") == -1);

    // 7. Часть названия в середине и слишком длинный запрос.
    check("Linear search: substring in the middle",
        searchTasksByName(tasks, "ond ta").size() == 1);

    check("Linear search: query longer than any name",
        searchTasksByName(tasks, "First task and much more text").empty());

    check("Linear search: several matches keep list order",
        searchTasksByName(tasks, "task").size() == 3 &&
        searchTasksByName(tasks, "task")[0].id == 1 &&
        searchTasksByName(tasks, "task")[2].id == 10);

    // 8. Одинаковые названия: бинарный поиск возвращает одну из них.
    std::vector<Task> duplicates = {
        {1, "Книга", 1, false, "2026-12-01"},
        {2, "книга", 2, false, "2026-12-02"},
        {3, "Фильм", 3, false, "2026-12-03"},
        {4, "Фильм", 3, false, "2026-12-04"},
        {5, "Яблоко", 4, false, "2026-12-05"}
    };

    int duplicateIndex = binarySearchByName(duplicates, "ФИЛЬМ");

    check("Binary search: duplicate names, one of them is found",
        duplicateIndex == 2 || duplicateIndex == 3);

    check("Linear search: duplicate names, all are found",
        searchTasksByName(duplicates, "фильм").size() == 2);

    // 9. Кириллица в обоих алгоритмах.
    check("Linear search: Cyrillic, upper case query",
        searchTasksByName(duplicates, "КНИГА").size() == 2);

    check("Binary search: Cyrillic, first element",
        binarySearchByName(duplicates, "книга") == 0 ||
        binarySearchByName(duplicates, "книга") == 1);

    check("Binary search: Cyrillic, last element",
        binarySearchByName(duplicates, "яблоко") == 4);

    check("Binary search: Cyrillic, missing name",
        binarySearchByName(duplicates, "груша") == -1);

    // 10. Поиск не изменяет исходный список.
    std::vector<Task> before = tasks;
    searchTasksByName(tasks, "task");
    binarySearchByName(sortedTasks, "Last task");

    check("Search does not modify the list",
        tasks.size() == before.size() && tasks[0].id == before[0].id);

    // Итог.
    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll search edge case tests passed!\n";
        return 0;
    }

    return 1;
}
