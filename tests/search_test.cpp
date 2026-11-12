
#include "search.h"

#include <iostream>
#include <vector>

int main() {
    std::vector<Task> tasks = {
        {5, "Learn Python", 2, false, "2026-11-15"},
        {2, "Prepare physics report", 3, false, "2026-11-10"},
        {8, "Learn C++", 1, false, "2026-11-20"},
        {1, "Finish C++ project", 1, true, "2026-11-25"},
        {4, "Read mathematics book", 4, false, "2026-12-01"}
    };

    int index = -1;
    
    std::cout << "=== SEARCH MODULE TEST ===\n\n";

    // Test 5: Search by name
    std::vector<Task> found = searchTasksByName(tasks, "c++");

    if (found.size() == 2) {
        std::cout << "[OK] Search by name\n";
    }
    else {
        std::cout << "[ERROR] Search by name\n";
        return 1;
    }

    // Test 6: Case-insensitive search
    found = searchTasksByName(tasks, "PYTHON");

    if (found.size() == 1) {
        std::cout << "[OK] Case-insensitive search\n";
    }
    else {
        std::cout << "[ERROR] Case-insensitive search\n";
        return 1;
    }

    // Test 7: Empty query
    found = searchTasksByName(tasks, "");

    if (found.empty()) {
        std::cout << "[OK] Empty query\n";
    }
    else {
        std::cout << "[ERROR] Empty query\n";
        return 1;
    }

        // Test 8: Binary search by full task name.
    // Список отсортирован по названию.
    std::vector<Task> tasksByName = {
        {1, "Finish C++ project", 1, true, "2026-11-25"},
        {8, "Learn C++", 1, false, "2026-11-20"},
        {5, "Learn Python", 2, false, "2026-11-15"},
        {2, "Prepare physics report", 3, false, "2026-11-10"},
        {4, "Read mathematics book", 4, false, "2026-12-01"}
    };

    index = binarySearchByName(
        tasksByName,
        "Prepare physics report"
    );

    if (index != -1 &&
        tasksByName[index].id == 2) {
        std::cout << "[OK] Binary search by name\n";
    }
    else {
        std::cout << "[ERROR] Binary search by name\n";
        return 1;
    }

    // Test 9: Binary search without case sensitivity.
    index = binarySearchByName(
        tasksByName,
        "LEARN PYTHON"
    );

    if (index != -1 &&
        tasksByName[index].id == 5) {
        std::cout << "[OK] Binary search by name: case-insensitive\n";
    }
    else {
        std::cout << "[ERROR] Binary search: case-insensitive\n";
        return 1;
    }

    // Test 10: Binary search with missing name.
    if (binarySearchByName(
        tasksByName,
        "Unknown task"
    ) == -1) {
        std::cout << "[OK] Binary search by name: missing task\n";
    }
    else {
        std::cout << "[ERROR] Binary search: missing task\n";
        return 1;
    }

    // Test 11: Binary search with empty name.
    if (binarySearchByName(tasksByName, "") == -1) {
        std::cout << "[OK] Binary search by name: empty query\n";
    }
    else {
        std::cout << "[ERROR] Binary search: empty query\n";
        return 1;
    }

    std::cout << "\nAll search tests passed!\n";

    return 0;
}
