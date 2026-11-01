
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

    std::cout << "\nAll sorting tests passed!\n";

    return 0;
}
