#include "filters.h"

#include <iostream>
#include <vector>
#include <string>

std::vector<Task> createTestTasks() {
    return {
        {1, "Learn C++", 1, false, "2026-10-20"},
        {2, "Prepare report", 3, false, "2026-10-31"},
        {3, "Finish project", 2, true, "2026-11-05"},
        {4, "Learn Python", 4, false, "2026-11-15"},
        {5, "Read book", 2, false, "2026-12-01"},
        {6, "Complete lab", 1, true, "2026-10-25"}
    };
}

bool testStatusFilter() {
    auto tasks = createTestTasks();
    auto result = filterByStatus(tasks, false);

    return result.size() == 4;
}

bool testPriorityFilter() {
    auto tasks = createTestTasks();
    auto result = filterByPriority(tasks, 1, 2);

    return result.size() == 4;
}

bool testDeadlineFilter() {
    auto tasks = createTestTasks();

    auto result = filterByDeadlineRange(
        tasks,
        "2026-11-01",
        "2026-11-30"
    );

    return result.size() == 2;
}

bool testOverdueFilter() {
    auto tasks = createTestTasks();
    auto result = filterOverdue(tasks, "2026-10-31");

    return result.size() == 1 && result[0].id == 1;
}

bool testDueTodayFilter() {
    auto tasks = createTestTasks();
    auto result = filterDueToday(tasks, "2026-10-31");

    return result.size() == 1 && result[0].id == 2;
}

bool testCombinedFilter() {
    auto tasks = createTestTasks();

    TaskFilters filters;

    filters.useStatus = true;
    filters.status = false;

    filters.usePriority = true;
    filters.minPriority = 1;
    filters.maxPriority = 2;

    filters.useDeadlineRange = true;
    filters.deadlineFrom = "2026-11-01";
    filters.deadlineTo = "2026-11-30";

    auto result = filterTasks(tasks, filters);

    return result.empty();
}

int main() {
    std::cout << "=== FILTERS MODULE TEST ===\n\n";

    if (!testStatusFilter()) {
        std::cout << "[ERROR] Status filter\n";
        return 1;
    }
    std::cout << "[OK] Status filter\n";

    if (!testPriorityFilter()) {
        std::cout << "[ERROR] Priority filter\n";
        return 1;
    }
    std::cout << "[OK] Priority filter\n";

    if (!testDeadlineFilter()) {
        std::cout << "[ERROR] Deadline filter\n";
        return 1;
    }
    std::cout << "[OK] Deadline filter\n";

    if (!testOverdueFilter()) {
        std::cout << "[ERROR] Overdue filter\n";
        return 1;
    }
    std::cout << "[OK] Overdue filter\n";

    if (!testDueTodayFilter()) {
        std::cout << "[ERROR] Due today filter\n";
        return 1;
    }
    std::cout << "[OK] Due today filter\n";

    if (!testCombinedFilter()) {
        std::cout << "[ERROR] Combined filter\n";
        return 1;
    }
    std::cout << "[OK] Combined filter\n";

    std::cout << "\nAll filters tests passed!\n";

    return 0;
}