// Тесты на файлах из tests/data (Role V).
// Проверяют загрузку корректных файлов, отклонение некорректных
// и ожидаемые результаты поиска, сортировки, фильтров и Top-N на наборе tasks_10.
// Ожидаемые значения получены независимым расчётом в tools/generate_test_data.py.

#include "filters.h"
#include "search.h"
#include "sorting.h"
#include "storage.h"
#include "text_utils.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifndef TEST_DATA_DIR
#error "TEST_DATA_DIR must point to tests/data (see CMakeLists.txt)"
#endif

namespace fs = std::filesystem;
using json = nlohmann::json;

static const std::string TODAY = "2026-12-07";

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

static std::string dataPath(const std::string& relative) {
    return (fs::path(TEST_DATA_DIR) / relative).string();
}

static bool sameTasks(const std::vector<Task>& a, const std::vector<Task>& b) {
    if (a.size() != b.size()) return false;

    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].id != b[i].id || a[i].name != b[i].name ||
            a[i].priority != b[i].priority || a[i].status != b[i].status ||
            a[i].deadline != b[i].deadline || a[i].tags != b[i].tags) {
            return false;
        }
    }

    return true;
}

static bool idsAre(const std::vector<Task>& tasks, const std::vector<int>& ids) {
    if (tasks.size() != ids.size()) return false;

    for (size_t i = 0; i < ids.size(); ++i) {
        if (tasks[i].id != ids[i]) return false;
    }

    return true;
}

static bool loadCSV(const std::string& relative, std::vector<Task>& tasks) {
    std::string error;
    return loadTasksFromCSV(dataPath(relative), tasks, error);
}

static bool loadJSON(const std::string& relative, std::vector<Task>& tasks) {
    std::string error;
    return loadTasksFromJSON(dataPath(relative), tasks, error);
}

// --------------------------------------------------
// 1. Корректные файлы
// --------------------------------------------------

static void testValidFiles() {
    std::cout << "\n=== VALID FILES ===\n";

    struct Case {
        const char* stem;
        size_t count;
    };

    const Case cases[] = {
        {"tasks_0", 0}, {"tasks_1", 1}, {"tasks_10", 10},
        {"tasks_100", 100}, {"tasks_special", 9}
    };

    for (const Case& c : cases) {
        std::vector<Task> fromCSV;
        std::vector<Task> fromJSON;

        bool csvOk = loadCSV(std::string("valid/") + c.stem + ".csv", fromCSV);
        bool jsonOk = loadJSON(std::string("valid/") + c.stem + ".json", fromJSON);

        check(csvOk && fromCSV.size() == c.count,
              std::string(c.stem) + ".csv: loaded " + std::to_string(c.count) + " tasks");
        check(jsonOk && fromJSON.size() == c.count,
              std::string(c.stem) + ".json: loaded " + std::to_string(c.count) + " tasks");
        check(sameTasks(fromCSV, fromJSON),
              std::string(c.stem) + ": CSV and JSON give identical tasks");
    }

    std::vector<Task> legacy;
    bool legacyOk = loadCSV("valid/tasks_legacy_5cols.csv", legacy);
    bool noTags = true;
    for (const Task& t : legacy) {
        if (!t.tags.empty()) noTags = false;
    }
    check(legacyOk && legacy.size() == 5 && noTags,
          "tasks_legacy_5cols.csv: old format loaded with empty tags");

    std::vector<Task> bom;
    check(loadCSV("valid/tasks_utf8_bom.csv", bom) && bom.size() == 3,
          "tasks_utf8_bom.csv: file with BOM loaded");

    std::vector<Task> crlf;
    check(loadCSV("valid/tasks_crlf.csv", crlf) && crlf.size() == 4
              && crlf[0].tags == std::vector<std::string>({"Книги", "Личное"}),
          "tasks_crlf.csv: Windows line endings loaded");
}

static void testSpecialCharacters() {
    std::cout << "\n=== SPECIAL CHARACTERS ===\n";

    for (const char* extension : {"csv", "json"}) {
        std::vector<Task> tasks;
        bool ok = std::string(extension) == "csv"
            ? loadCSV("valid/tasks_special.csv", tasks)
            : loadJSON("valid/tasks_special.json", tasks);

        std::string label = std::string("tasks_special.") + extension + ": ";

        check(ok && tasks.size() == 9, label + "loaded");
        if (!ok || tasks.size() != 9) continue;

        check(tasks[0].name == "Купить хлеб, молоко и яйца", label + "comma in name");
        check(tasks[1].name == "Прочитать главу \"Введение\" в «Дюне»", label + "quotes in name");
        check(tasks[2].name == "Подготовить список:\nпункт 1\nпункт 2", label + "line breaks in name");
        check(tasks[3].name == "Проверить   пробелы   внутри", label + "inner spaces kept");
        check(tasks[6].name == "Купить 🍎 и 🍌", label + "emoji in name");
        check(tasks[8].tags == std::vector<std::string>({"Книги, детективы", "\"Особый\" тег"}),
              label + "tags with comma and quotes");
    }
}

// --------------------------------------------------
// 2. Ожидаемые результаты на tasks_10
// --------------------------------------------------

static void checkTasks10(const std::vector<Task>& tasks, const std::string& label) {
    // Сортировка тремя алгоритмами по трём полям
    struct Expected {
        SortField field;
        const char* name;
        std::vector<int> ids;
    };

    const Expected expected[] = {
        {SortField::PRIORITY, "priority", {3, 5, 1, 7, 9, 2, 8, 4, 10, 6}},
        {SortField::DEADLINE, "deadline", {9, 2, 8, 5, 4, 3, 1, 7, 10, 6}},
        {SortField::NAME, "name", {6, 7, 5, 8, 2, 4, 1, 9, 3, 10}}
    };

    for (const Expected& e : expected) {
        std::vector<Task> q = tasks;
        std::vector<Task> i = tasks;
        std::vector<Task> m = tasks;

        quickSort(q, e.field);
        insertionSort(i, e.field);
        mergeSort(m, e.field);

        check(idsAre(q, e.ids), label + "Quick Sort by " + e.name);
        check(idsAre(i, e.ids), label + "Insertion Sort by " + e.name);
        check(idsAre(m, e.ids), label + "Merge Sort by " + e.name);
    }

    // Top-N
    check(idsAre(getTopNByPriority(tasks, 3), {3, 5, 1}), label + "Top-3");
    check(idsAre(getTopNByPriority(tasks, 5), {3, 5, 1, 7, 9}), label + "Top-5");

    // Статус и приоритеты (основа статистики)
    check(filterByStatus(tasks, true).size() == 2, label + "2 completed tasks");
    check(filterByStatus(tasks, false).size() == 8, label + "8 not completed tasks");

    const size_t distribution[] = {2, 3, 2, 2, 1};
    bool distributionOk = true;
    for (int p = 1; p <= 5; ++p) {
        if (filterByPriority(tasks, p, p).size() != distribution[p - 1]) {
            distributionOk = false;
        }
    }
    check(distributionOk, label + "priority distribution 2,3,2,2,1");

    // Просроченные и срок сегодня
    check(idsAre(filterOverdue(tasks, TODAY), {5, 9}), label + "overdue tasks");
    check(idsAre(filterDueToday(tasks, TODAY), {4}), label + "due today");

    // Теги
    check(idsAre(filterByTags(tasks, {"Книги"}), {1, 9}), label + "tag Книги");
    check(idsAre(filterByTags(tasks, {"книги"}), {1, 9}), label + "tag книги (lower case)");
    check(idsAre(filterByTags(tasks, {"Учёба", "Программирование"}, true), {3, 5}),
          label + "tags AND");
    check(idsAre(filterByTags(tasks, {"Книги", "Игры"}, false), {1, 4, 9}),
          label + "tags OR");

    // Комбинированные фильтры
    TaskFilters pending;
    pending.useStatus = true;
    pending.status = false;
    pending.usePriority = true;
    pending.minPriority = 1;
    pending.maxPriority = 2;
    check(idsAre(filterTasks(tasks, pending), {1, 3, 5, 7, 9}),
          label + "combined: not completed + priority 1-2");

    pending.useDeadlineRange = true;
    pending.deadlineFrom = "2026-12-01";
    pending.deadlineTo = "2026-12-31";
    check(idsAre(filterTasks(tasks, pending), {1, 3, 5, 7}),
          label + "combined: not completed + priority 1-2 + December");

    // Поиск
    check(idsAre(searchTasksByName(tasks, "прочитать"), {1, 9}), label + "linear search 'прочитать'");
    check(idsAre(searchTasksByName(tasks, "ПРОЧИТАТЬ"), {1, 9}), label + "linear search upper case");
    check(idsAre(searchTasksByName(tasks, "чистый код"), {9}), label + "linear search 'чистый код'");
    check(searchTasksByName(tasks, "несуществующая").empty(), label + "linear search: no match");

    std::vector<Task> byName = tasks;
    mergeSort(byName, SortField::NAME);

    int index = binarySearchByName(byName, "ПОСМОТРЕТЬ «ИНТЕРСТЕЛЛАР»");
    check(index >= 0 && byName[index].id == 2, label + "binary search: Cyrillic, upper case");

    index = binarySearchByName(byName, "пройти hades");
    check(index >= 0 && byName[index].id == 4, label + "binary search: mixed Cyrillic and Latin");

    check(binarySearchByName(byName, "Такой задачи нет") == -1, label + "binary search: missing");
}

static void testTasks10() {
    std::cout << "\n=== EXPECTED RESULTS ON tasks_10 ===\n";

    std::vector<Task> fromCSV;
    std::vector<Task> fromJSON;

    if (!loadCSV("valid/tasks_10.csv", fromCSV) || !loadJSON("valid/tasks_10.json", fromJSON)) {
        check(false, "tasks_10 files could not be loaded");
        return;
    }

    checkTasks10(fromCSV, "CSV: ");
    checkTasks10(fromJSON, "JSON: ");
}

// --------------------------------------------------
// 3. Набор на 100 задач
// --------------------------------------------------

static void testTasks100() {
    std::cout << "\n=== tasks_100 ===\n";

    std::vector<Task> tasks;

    if (!loadJSON("valid/tasks_100.json", tasks)) {
        check(false, "tasks_100.json could not be loaded");
        return;
    }

    std::string error;
    check(validateTasks(tasks, error), "tasks_100: all tasks are valid, IDs unique");

    bool ids = tasks.size() == 100;
    for (size_t i = 0; ids && i < tasks.size(); ++i) {
        if (tasks[i].id != static_cast<int>(i) + 1) ids = false;
    }
    check(ids, "tasks_100: IDs are 1..100");

    bool allPriorities = true;
    for (int p = 1; p <= 5; ++p) {
        if (filterByPriority(tasks, p, p).empty()) allPriorities = false;
    }
    check(allPriorities, "tasks_100: every priority 1-5 is present");

    check(!filterByStatus(tasks, true).empty() && !filterByStatus(tasks, false).empty(),
          "tasks_100: both statuses are present");

    check(!filterOverdue(tasks, TODAY).empty(), "tasks_100: has overdue tasks");

    for (const char* tag : {"Книги", "Фильмы", "Сериалы", "Игры"}) {
        check(!filterByTags(tasks, {tag}).empty(),
              std::string("tasks_100: library category present: ") + tag);
    }

    const SortField fields[] = {SortField::PRIORITY, SortField::DEADLINE, SortField::NAME};
    const char* names[] = {"priority", "deadline", "name"};

    for (int f = 0; f < 3; ++f) {
        std::vector<Task> q = tasks;
        std::vector<Task> i = tasks;
        std::vector<Task> m = tasks;

        quickSort(q, fields[f]);
        insertionSort(i, fields[f]);
        mergeSort(m, fields[f]);

        check(sameTasks(q, i) && sameTasks(i, m),
              std::string("tasks_100: three sorting algorithms agree by ") + names[f]);
    }

    std::vector<Task> sorted = tasks;
    mergeSort(sorted, SortField::PRIORITY);
    std::vector<Task> top10 = getTopNByPriority(tasks, 10);

    bool prefix = top10.size() == 10;
    for (size_t i = 0; prefix && i < 10; ++i) {
        if (top10[i].id != sorted[i].id) prefix = false;
    }
    check(prefix, "tasks_100: Top-10 equals prefix of full sort");

    // Сохранение и повторная загрузка
    const std::string csvPath = "data_roundtrip_100.csv";
    const std::string jsonPath = "data_roundtrip_100.json";

    std::vector<Task> fromCSV;
    std::vector<Task> fromJSON;

    bool saved = saveTasksToCSV(tasks, csvPath, error) && saveTasksToJSON(tasks, jsonPath, error);
    bool loaded = loadTasksFromCSV(csvPath, fromCSV, error) && loadTasksFromJSON(jsonPath, fromJSON, error);

    check(saved && loaded && sameTasks(tasks, fromCSV) && sameTasks(tasks, fromJSON),
          "tasks_100: save and reload in both formats gives the same tasks");

    std::remove(csvPath.c_str());
    std::remove(jsonPath.c_str());
}

// --------------------------------------------------
// 4. Некорректные файлы
// --------------------------------------------------

static void testInvalidFiles(const std::string& folder, const std::string& extension) {
    std::cout << "\n=== INVALID " << extension << " FILES ===\n";

    int files = 0;
    int rejected = 0;

    for (const auto& entry : fs::directory_iterator(dataPath(folder))) {
        if (!entry.is_regular_file() || entry.path().extension() != extension) continue;

        ++files;

        // Заранее заполненный список: после ошибки он не должен измениться
        std::vector<Task> tasks = {Task{100, "Existing", 2, false, "2026-12-01", {"Тест"}}};
        const std::vector<Task> before = tasks;

        std::string error;
        bool ok = extension == ".csv"
            ? loadTasksFromCSV(entry.path().string(), tasks, error)
            : loadTasksFromJSON(entry.path().string(), tasks, error);

        if (!ok && !error.empty() && sameTasks(tasks, before)) {
            ++rejected;
        }
        else {
            std::cout << "[FAIL] not rejected correctly: "
                      << entry.path().filename().string() << '\n';
            ++failed;
        }
    }

    check(files >= 25, "found at least 25 invalid " + extension + " files (found "
                           + std::to_string(files) + ")");

    if (rejected == files) {
        std::cout << "[OK] all " << files << " invalid " << extension
                  << " files rejected with an error, the list is unchanged\n";
        ++passed;
    }
}

// --------------------------------------------------
// 5. Файлы зависимостей
// --------------------------------------------------

static void testDependencyFiles() {
    std::cout << "\n=== DEPENDENCY FILES ===\n";

    std::vector<Task> tasks;
    loadJSON("valid/tasks_10.json", tasks);

    auto idExists = [&](int id) {
        for (const Task& t : tasks) {
            if (t.id == id) return true;
        }
        return false;
    };

    try {
        std::ifstream validFile(dataPath("dependencies/deps_tasks10_valid.json"));
        json valid = json::parse(validFile);

        bool ok = valid.is_array() && valid.size() == 3;
        for (const auto& item : valid) {
            ok = ok && item.contains("taskId") && item.contains("dependsOn")
                && idExists(item["taskId"].get<int>())
                && idExists(item["dependsOn"].get<int>());
        }
        check(ok, "deps_tasks10_valid.json: 3 dependencies between existing tasks");

        std::ifstream invalidFile(dataPath("dependencies/deps_tasks10_invalid.json"));
        json invalid = json::parse(invalidFile);

        bool invalidOk = invalid.is_array() && invalid.size() >= 4;
        for (const auto& item : invalid) {
            invalidOk = invalidOk && item.contains("taskId") && item.contains("dependsOn")
                && item.contains("reason") && item.contains("expect");
        }
        check(invalidOk, "deps_tasks10_invalid.json: every entry has reason and expected response");
    }
    catch (const std::exception& e) {
        std::cout << "Exception: " << e.what() << '\n';
        check(false, "dependency files are valid JSON");
    }
}

int main() {
    std::cout << "=== DATA FILES TEST (" << TEST_DATA_DIR << ") ===\n";

    testValidFiles();
    testSpecialCharacters();
    testTasks10();
    testTasks100();
    testInvalidFiles("invalid/csv", ".csv");
    testInvalidFiles("invalid/json", ".json");
    testDependencyFiles();

    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll data file tests passed!\n";
        return 0;
    }

    return 1;
}
