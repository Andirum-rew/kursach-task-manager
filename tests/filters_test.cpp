/*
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
*/


#include "filters.h"

#include <iostream>
#include <vector>
#include <string>

// Создание тестовых задач
std::vector<Task> createTestTasks() {
    return {
        {1, "Learn C++", 1, false, "2026-10-20",
            {"Programming", "Education"}},

        {2, "Prepare report", 3, false, "2026-10-31",
            {"Education", "Work"}},

        {3, "Finish project", 2, true, "2026-11-05",
            {"Programming", "Work"}},

        {4, "Learn Python", 4, false, "2026-11-15",
            {"Programming", "Education"}},

        {5, "Read book", 2, false, "2026-12-01",
            {"Books", "Education"}},

        {6, "Complete lab", 1, true, "2026-10-25",
            {"Programming", "University"}}
    };
}

// --------------------------------------------------
// Старые тесты
// --------------------------------------------------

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

// --------------------------------------------------
// Новые тесты тегов
// --------------------------------------------------

// Проверка фильтрации по одному тегу
bool testSingleTagFilter() {
    auto tasks = createTestTasks();

    auto result = filterByTags(
        tasks,
        {"Books"}
    );

    return result.size() == 1 &&
           result[0].id == 5;
}

// Проверка режима И
// Задача должна содержать все выбранные теги
bool testAllTagsFilter() {
    auto tasks = createTestTasks();

    auto result = filterByTags(
        tasks,
        {"Programming", "Education"},
        true
    );

    return result.size() == 2 &&
           result[0].id == 1 &&
           result[1].id == 4;
}

// Проверка режима ИЛИ
// Достаточно наличия хотя бы одного выбранного тега
bool testAnyTagFilter() {
    auto tasks = createTestTasks();

    auto result = filterByTags(
        tasks,
        {"Books", "Work"},
        false
    );

    return result.size() == 3;
}

// Проверка фильтрации с пустым списком тегов
bool testEmptyTagsFilter() {
    auto tasks = createTestTasks();

    auto result = filterByTags(
        tasks,
        {}
    );

    return result.empty();
}

// Проверка комбинированной фильтрации с тегами
bool testCombinedTagFilter() {
    auto tasks = createTestTasks();

    TaskFilters filters;

    filters.useStatus = true;
    filters.status = false;

    filters.usePriority = true;
    filters.minPriority = 1;
    filters.maxPriority = 3;

    filters.useTags = true;
    filters.tags = {"Programming", "Education"};
    filters.matchAllTags = true;

    auto result = filterTasks(tasks, filters);

    return result.size() == 1 &&
           result[0].id == 1;
}

// Проверка режима ИЛИ в комбинированной фильтрации
bool testCombinedAnyTagFilter() {
    auto tasks = createTestTasks();

    TaskFilters filters;

    filters.useTags = true;
    filters.tags = {"Books", "Work"};
    filters.matchAllTags = false;

    auto result = filterTasks(tasks, filters);

    return result.size() == 3;
}

// --------------------------------------------------
// Главная функция
// --------------------------------------------------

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

    // Новые тесты
    if (!testSingleTagFilter()) {
        std::cout << "[ERROR] Single tag filter\n";
        return 1;
    }
    std::cout << "[OK] Single tag filter\n";

    if (!testAllTagsFilter()) {
        std::cout << "[ERROR] All tags filter (AND)\n";
        return 1;
    }
    std::cout << "[OK] All tags filter (AND)\n";

    if (!testAnyTagFilter()) {
        std::cout << "[ERROR] Any tag filter (OR)\n";
        return 1;
    }
    std::cout << "[OK] Any tag filter (OR)\n";

    if (!testEmptyTagsFilter()) {
        std::cout << "[ERROR] Empty tags filter\n";
        return 1;
    }
    std::cout << "[OK] Empty tags filter\n";

    if (!testCombinedTagFilter()) {
        std::cout << "[ERROR] Combined tag filter\n";
        return 1;
    }
    std::cout << "[OK] Combined tag filter\n";

    if (!testCombinedAnyTagFilter()) {
        std::cout << "[ERROR] Combined OR tag filter\n";
        return 1;
    }
    std::cout << "[OK] Combined OR tag filter\n";

    std::cout << "\nAll filters tests passed!\n";

    return 0;
}