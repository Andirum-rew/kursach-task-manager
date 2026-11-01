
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

    std::cout << "=== SEARCH MODULE TEST ===\n\n";

    // Test 1: Linear search
    int index = linearSearchById(tasks, 8);

    if (index != -1 && tasks[index].name == "Learn C++") {
        std::cout << "[OK] Linear search\n";
    }
    else {
        std::cout << "[ERROR] Linear search\n";
        return 1;
    }

    // Test 2: Missing ID
    if (linearSearchById(tasks, 100) == -1) {
        std::cout << "[OK] Linear search: missing ID\n";
    }
    else {
        std::cout << "[ERROR] Missing ID\n";
        return 1;
    }

    // Test 3: Binary search
    std::vector<Task> sortedTasks = {
        {1, "Finish C++ project", 1, true, "2026-11-25"},
        {2, "Prepare physics report", 3, false, "2026-11-10"},
        {4, "Read mathematics book", 4, false, "2026-12-01"},
        {5, "Learn Python", 2, false, "2026-11-15"},
        {8, "Learn C++", 1, false, "2026-11-20"}
    };

    index = binarySearchById(sortedTasks, 5);

    if (index != -1 && sortedTasks[index].name == "Learn Python") {
        std::cout << "[OK] Binary search\n";
    }
    else {
        std::cout << "[ERROR] Binary search\n";
        return 1;
    }

    // Test 4: Binary search with missing ID
    if (binarySearchById(sortedTasks, 100) == -1) {
        std::cout << "[OK] Binary search: missing ID\n";
    }
    else {
        std::cout << "[ERROR] Binary search: missing ID\n";
        return 1;
    }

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

    std::cout << "\nAll search tests passed!\n";

    return 0;
}
