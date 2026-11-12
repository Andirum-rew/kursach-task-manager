
#include "sorting.h"

#include <iostream>
#include <vector>
#include <string>

bool isSorted(
    const std::vector<Task>& tasks,
    SortField field
) {
    for (int i = 1; i < static_cast<int>(tasks.size()); i++) {
        const Task& a = tasks[i - 1];
        const Task& b = tasks[i];

        switch (field) {
            case SortField::ID:
                if (a.id > b.id) return false;
                break;

            case SortField::PRIORITY:
                if (a.priority > b.priority) return false;
                if (a.priority == b.priority && a.id > b.id) {
                    return false;
                }
                break;

            case SortField::DEADLINE:
                if (a.deadline > b.deadline) return false;
                if (a.deadline == b.deadline && a.id > b.id) {
                    return false;
                }
                break;

            case SortField::NAME:
                if (a.name > b.name) return false;
                if (a.name == b.name && a.id > b.id) {
                    return false;
                }
                break;
        }
    }

    return true;
}


std::vector<Task> createTestTasks() {
    return {
        {5, "Learn Python", 2, false, "2026-11-15"},
        {2, "Prepare physics report", 3, false, "2026-11-10"},
        {8, "Learn C++", 1, false, "2026-11-20"},
        {1, "Finish C++ project", 1, true, "2026-11-25"},
        {4, "Read mathematics book", 4, false, "2026-12-01"}
    };
}


bool testAlgorithm(
    const std::string& algorithmName,
    void (*sortFunction)(std::vector<Task>&, SortField)
) {
    SortField fields[] = {
        SortField::ID,
        SortField::PRIORITY,
        SortField::DEADLINE,
        SortField::NAME
    };

    for (SortField field : fields) {
        std::vector<Task> tasks = createTestTasks();

        sortFunction(tasks, field);

        if (!isSorted(tasks, field)) {
            std::cout << "[ERROR] " << algorithmName
                      << " failed\n";
            return false;
        }
    }

    std::cout << "[OK] " << algorithmName
              << " passed all fields\n";

    return true;
}


bool testTopNByPriority() {
    std::cout << "\n=== TOP-N TESTS ===\n";

    std::vector<Task> tasks = createTestTasks();

    // Save the original list to check that it is not modified.
    std::vector<Task> originalTasks = tasks;

    // Test 1: Get the 3 highest-priority tasks.
    std::vector<Task> top3 = getTopNByPriority(tasks, 3);

    if (top3.size() != 3) {
        std::cout << "[ERROR] Top-3 returned wrong number of tasks\n";
        return false;
    }

    // Expected order:
    // Priority 1: ID 1, ID 8
    // Priority 2: ID 5
    if (top3[0].id != 1 ||
        top3[1].id != 8 ||
        top3[2].id != 5) {
        std::cout << "[ERROR] Top-3 priority order is incorrect\n";
        return false;
    }

    std::cout << "[OK] Top-3 priority tasks\n";

    // Test 2: N is greater than the number of tasks.
    std::vector<Task> topAll = getTopNByPriority(tasks, 100);

    if (topAll.size() != tasks.size()) {
        std::cout << "[ERROR] Top-N with large N failed\n";
        return false;
    }

    std::cout << "[OK] N greater than task count\n";

    // Test 3: N = 0.
    std::vector<Task> topZero = getTopNByPriority(tasks, 0);

    if (!topZero.empty()) {
        std::cout << "[ERROR] N = 0 should return an empty vector\n";
        return false;
    }

    std::cout << "[OK] N = 0\n";

    // Test 4: Negative N.
    std::vector<Task> topNegative = getTopNByPriority(tasks, -1);

    if (!topNegative.empty()) {
        std::cout << "[ERROR] Negative N should return an empty vector\n";
        return false;
    }

    std::cout << "[OK] Negative N\n";

    // Test 5: Original vector must remain unchanged.
    for (int i = 0; i < static_cast<int>(tasks.size()); i++) {
        if (tasks[i].id != originalTasks[i].id) {
            std::cout << "[ERROR] Original tasks were modified\n";
            return false;
        }
    }

    std::cout << "[OK] Original vector remains unchanged\n";

    return true;
}

int main() {
    std::cout << "=== SORTING MODULE TEST ===\n\n";

    if (!testAlgorithm("Quick Sort", quickSort)) {
        return 1;
    }

    if (!testAlgorithm("Insertion Sort", insertionSort)) {
        return 1;
    }

    if (!testAlgorithm("Merge Sort", mergeSort)) {
        return 1;
    }

    // Test empty vector
    std::vector<Task> emptyTasks;

    quickSort(emptyTasks, SortField::ID);
    insertionSort(emptyTasks, SortField::ID);
    mergeSort(emptyTasks, SortField::ID);

    std::cout << "[OK] Empty vector\n";

    if (!testTopNByPriority()) {
        return 1;
    }
    
    std::cout << "\nAll sorting tests passed!\n";

    return 0;
    
}
