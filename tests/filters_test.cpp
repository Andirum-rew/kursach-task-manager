#include "filters.h"

#include <iostream>
#include <string>
#include <vector>

// --------------------------------------------------
// Вспомогательные функции
// --------------------------------------------------

static int passed = 0;
static int failed = 0;

static void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[OK] " << name << '\n';
        ++passed;
    }
    else {
        std::cout << "[FAIL] " << name << '\n';
        ++failed;
    }
}

// Проверяет, что результат содержит ровно перечисленные ID в указанном порядке
static bool idsAre(const std::vector<Task>& result, const std::vector<int>& ids) {
    if (result.size() != ids.size()) return false;
    for (size_t i = 0; i < ids.size(); ++i) {
        if (result[i].id != ids[i]) return false;
    }
    return true;
}

// Тестовые задачи (теги — латиница, как в первой версии тестов)
static std::vector<Task> createTestTasks() {
    return {
        {1, "Learn C++", 1, false, "2026-10-20", {"Programming", "Education"}},
        {2, "Prepare report", 3, false, "2026-10-31", {"Education", "Work"}},
        {3, "Finish project", 2, true, "2026-11-05", {"Programming", "Work"}},
        {4, "Learn Python", 4, false, "2026-11-15", {"Programming", "Education"}},
        {5, "Read book", 2, false, "2026-12-01", {"Books", "Education"}},
        {6, "Complete lab", 1, true, "2026-10-25", {"Programming", "University"}}
    };
}

// Задачи библиотеки с кириллическими тегами
static std::vector<Task> createLibraryTasks() {
    return {
        {1, "Прочитать «Дюна»", 2, false, "2026-12-20", {"Книги", "Личное"}},
        {2, "Посмотреть «Интерстеллар»", 3, true, "2026-11-30", {"Фильмы"}},
        {3, "Пройти Hades", 4, false, "2026-12-07", {"Игры", "Личное"}},
        {4, "Без тегов", 3, false, "2026-12-10", {}}
    };
}

// --------------------------------------------------
// Простые фильтры
// --------------------------------------------------

static void testStatus() {
    auto tasks = createTestTasks();

    check(idsAre(filterByStatus(tasks, false), {1, 2, 4, 5}), "Status: not completed");
    check(idsAre(filterByStatus(tasks, true), {3, 6}), "Status: completed");
    check(filterByStatus({}, true).empty(), "Status: empty input");
}

static void testPriority() {
    auto tasks = createTestTasks();

    check(idsAre(filterByPriority(tasks, 1, 2), {1, 3, 5, 6}), "Priority: range 1-2");
    check(idsAre(filterByPriority(tasks, 4, 4), {4}), "Priority: single value");
    check(filterByPriority(tasks, 5, 5).empty(), "Priority: no match");
    check(filterByPriority(tasks, 1, 5).size() == 6, "Priority: whole range");
    check(filterByPriority(tasks, 0, 3).empty(), "Priority: below range rejected");
    check(filterByPriority(tasks, 1, 6).empty(), "Priority: above range rejected");
    check(filterByPriority(tasks, 3, 2).empty(), "Priority: min greater than max rejected");
}

static void testDeadline() {
    auto tasks = createTestTasks();

    check(idsAre(filterByDeadlineRange(tasks, "2026-11-01", "2026-11-30"), {3, 4}),
          "Deadline: November");
    check(idsAre(filterByDeadlineRange(tasks, "2026-10-20", "2026-10-20"), {1}),
          "Deadline: boundaries are inclusive (single day)");
    check(idsAre(filterByDeadlineRange(tasks, "2026-10-31", "2026-11-05"), {2, 3}),
          "Deadline: both boundaries inclusive");
    check(filterByDeadlineRange(tasks, "2027-01-01", "2027-12-31").empty(),
          "Deadline: no match");
    check(filterByDeadlineRange(tasks, "2026-12-01", "2026-11-01").empty(),
          "Deadline: from later than to rejected");
}

static void testOverdueAndToday() {
    auto tasks = createTestTasks();

    check(idsAre(filterOverdue(tasks, "2026-10-31"), {1}),
          "Overdue: only not completed tasks before today");
    check(idsAre(filterOverdue(tasks, "2026-12-31"), {1, 2, 4, 5}),
          "Overdue: completed tasks are never overdue");
    check(filterOverdue(tasks, "2026-10-01").empty(), "Overdue: nothing overdue");
    check(idsAre(filterDueToday(tasks, "2026-10-31"), {2}), "Due today: match");
    check(filterDueToday(tasks, "2026-11-05").empty(),
          "Due today: completed task is not included");
    check(filterDueToday(tasks, "2026-09-01").empty(), "Due today: no match");
}

// --------------------------------------------------
// Теги
// --------------------------------------------------

static void testTags() {
    auto tasks = createTestTasks();

    check(idsAre(filterByTags(tasks, {"Books"}), {5}), "Tags: single tag");
    check(idsAre(filterByTags(tasks, {"Programming", "Education"}, true), {1, 4}),
          "Tags: AND");
    check(idsAre(filterByTags(tasks, {"Books", "Work"}, false), {2, 3, 5}), "Tags: OR");
    check(filterByTags(tasks, {}).empty(), "Tags: empty list of tags");
    check(filterByTags(tasks, {"   "}).empty(), "Tags: blank tag rejected");
    check(filterByTags(tasks, {"Unknown"}).empty(), "Tags: unknown tag");
    check(filterByTags(tasks, {"Programming", "Unknown"}, true).empty(),
          "Tags: AND with unknown tag");
    check(idsAre(filterByTags(tasks, {"  Books  "}), {5}), "Tags: spaces around tag ignored");

    auto library = createLibraryTasks();

    check(idsAre(filterByTags(library, {"Книги"}), {1}), "Tags: Cyrillic tag");
    check(idsAre(filterByTags(library, {"книги"}), {1}), "Tags: Cyrillic, lower case query");
    check(idsAre(filterByTags(library, {"ИГРЫ"}), {3}), "Tags: Cyrillic, upper case query");
    check(idsAre(filterByTags(library, {"Личное"}), {1, 3}), "Tags: shared tag");
    check(idsAre(filterByTags(library, {"книги", "ФИЛЬМЫ"}, false), {1, 2}),
          "Tags: Cyrillic OR ignoring case");
    check(filterByTags(library, {"Книги", "Фильмы"}, true).empty(),
          "Tags: Cyrillic AND, no task has both");
}

// --------------------------------------------------
// Комбинированная фильтрация
// --------------------------------------------------

static void testCombined() {
    auto tasks = createTestTasks();

    // Не выполнено, приоритет 1-2, срок в октябре: подходит только задача 1
    TaskFilters october;
    october.useStatus = true;
    october.status = false;
    october.usePriority = true;
    october.minPriority = 1;
    october.maxPriority = 2;
    october.useDeadlineRange = true;
    october.deadlineFrom = "2026-10-01";
    october.deadlineTo = "2026-10-31";
    check(idsAre(filterTasks(tasks, october), {1}), "Combined: status + priority + deadline");

    // Те же условия, но срок в ноябре: ни одна задача не подходит
    TaskFilters november = october;
    november.deadlineFrom = "2026-11-01";
    november.deadlineTo = "2026-11-30";
    check(filterTasks(tasks, november).empty(), "Combined: no task matches all conditions");

    // Только статус
    TaskFilters onlyStatus;
    onlyStatus.useStatus = true;
    onlyStatus.status = true;
    check(idsAre(filterTasks(tasks, onlyStatus), {3, 6}), "Combined: only status");

    // Без условий: все задачи
    TaskFilters none;
    check(filterTasks(tasks, none).size() == tasks.size(), "Combined: no conditions");

    // Статус + приоритет + теги (AND)
    TaskFilters tagged;
    tagged.useStatus = true;
    tagged.status = false;
    tagged.usePriority = true;
    tagged.minPriority = 1;
    tagged.maxPriority = 3;
    tagged.useTags = true;
    tagged.tags = {"Programming", "Education"};
    tagged.matchAllTags = true;
    check(idsAre(filterTasks(tasks, tagged), {1}), "Combined: status + priority + tags AND");

    // Теги ИЛИ
    TaskFilters anyTag;
    anyTag.useTags = true;
    anyTag.tags = {"Books", "Work"};
    anyTag.matchAllTags = false;
    check(idsAre(filterTasks(tasks, anyTag), {2, 3, 5}), "Combined: tags OR");

    // Все четыре условия сразу
    TaskFilters all;
    all.useStatus = true;
    all.status = false;
    all.usePriority = true;
    all.minPriority = 1;
    all.maxPriority = 2;
    all.useDeadlineRange = true;
    all.deadlineFrom = "2026-10-01";
    all.deadlineTo = "2026-12-31";
    all.useTags = true;
    all.tags = {"Education"};
    check(idsAre(filterTasks(tasks, all), {1, 5}), "Combined: all four conditions");

    // Некорректные условия
    TaskFilters badPriority;
    badPriority.usePriority = true;
    badPriority.minPriority = 0;
    badPriority.maxPriority = 3;
    check(filterTasks(tasks, badPriority).empty(), "Combined: invalid priority range");

    TaskFilters badDates;
    badDates.useDeadlineRange = true;
    badDates.deadlineFrom = "2026-12-31";
    badDates.deadlineTo = "2026-01-01";
    check(filterTasks(tasks, badDates).empty(), "Combined: invalid deadline range");

    TaskFilters badTags;
    badTags.useTags = true;
    check(filterTasks(tasks, badTags).empty(), "Combined: empty tag list rejected");

    // Результат не меняет исходный список
    check(tasks.size() == 6, "Combined: input is not modified");
    check(filterTasks({}, none).empty(), "Combined: empty input");
}

int main() {
    std::cout << "=== FILTERS MODULE TEST ===\n\n";

    testStatus();
    testPriority();
    testDeadline();
    testOverdueAndToday();
    testTags();
    testCombined();

    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll filters tests passed!\n";
        return 0;
    }

    return 1;
}
