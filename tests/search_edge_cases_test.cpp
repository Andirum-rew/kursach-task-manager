
#include "search.h"

#include <iostream>
#include <vector>

int main() {
    std::cout << "=== SEARCH EDGE CASES TEST ===\n\n";

    int passed = 0;
    int failed = 0;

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

    // 1. Пустой список
    std::vector<Task> emptyTasks;

    check("Linear search in empty vector",
        linearSearchById(emptyTasks, 1) == -1);

    check("Binary search in empty vector",
        binarySearchById(emptyTasks, 1) == -1);

    check("Name search in empty vector",
        searchTasksByName(emptyTasks, "C++").empty());

    // 2. Список из одной задачи
    std::vector<Task> oneTask = {
        {10, "Learn C++", 1, false, "2026-12-01"}
    };

    check("Linear search: one element found",
        linearSearchById(oneTask, 10) == 0);

    check("Linear search: one element missing",
        linearSearchById(oneTask, 20) == -1);

    check("Binary search: one element found",
        binarySearchById(oneTask, 10) == 0);

    check("Binary search: one element missing",
        binarySearchById(oneTask, 20) == -1);

    // 3. Первый и последний элементы
    std::vector<Task> tasks = {
        {1, "First task", 1, false, "2026-11-01"},
        {5, "Second task", 2, false, "2026-11-02"},
        {10, "Last task", 3, false, "2026-11-03"}
    };

    check("Linear search: first element",
        linearSearchById(tasks, 1) == 0);

    check("Linear search: last element",
        linearSearchById(tasks, 10) == 2);

    check("Binary search: first element",
        binarySearchById(tasks, 1) == 0);

    check("Binary search: last element",
        binarySearchById(tasks, 10) == 2);

    // 4. Несуществующий ID
    check("Binary search: missing middle ID",
        binarySearchById(tasks, 7) == -1);

    // Итог
    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll search edge case tests passed!\n";
        return 0;
    }

    return 1;
}
