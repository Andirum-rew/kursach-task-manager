#include "sorting.h"
#include "text_utils.h"

#include <iostream>
#include <random>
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

// Проверяет порядок. Для NAME используется то же сравнение,
// что и в самой сортировке: без учёта регистра, латиница и кириллица.
static bool isSorted(const std::vector<Task>& tasks, SortField field) {
    for (size_t i = 1; i < tasks.size(); ++i) {
        const Task& a = tasks[i - 1];
        const Task& b = tasks[i];

        switch (field) {
            case SortField::ID:
                if (a.id >= b.id) return false;
                break;

            case SortField::PRIORITY:
                if (a.priority > b.priority) return false;
                if (a.priority == b.priority && a.id > b.id) return false;
                break;

            case SortField::DEADLINE:
                if (a.deadline > b.deadline) return false;
                if (a.deadline == b.deadline && a.id > b.id) return false;
                break;

            case SortField::NAME: {
                int cmp = compareNoCase(a.name, b.name);
                if (cmp > 0) return false;
                if (cmp == 0 && a.id > b.id) return false;
                break;
            }
        }
    }

    return true;
}

// Все задачи сохранились: те же ID, без потерь и дублей (ID должны быть 1..n).
static bool samePermutation(const std::vector<Task>& original,
                            const std::vector<Task>& sorted) {
    if (original.size() != sorted.size()) return false;

    std::vector<int> count(original.size() + 1, 0);

    for (const Task& t : original) {
        if (t.id < 1 || t.id > static_cast<int>(original.size())) return false;
        ++count[t.id];
    }
    for (const Task& t : sorted) {
        if (t.id < 1 || t.id > static_cast<int>(original.size())) return false;
        --count[t.id];
    }
    for (int c : count) {
        if (c != 0) return false;
    }

    return true;
}

static bool sameOrder(const std::vector<Task>& a, const std::vector<Task>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].id != b[i].id) return false;
    }
    return true;
}

static Task makeTask(int id, const std::string& name, int priority,
                     const std::string& deadline) {
    Task t;
    t.id = id;
    t.name = name;
    t.priority = priority;
    t.deadline = deadline;
    return t;
}

static std::vector<Task> createTestTasks() {
    return {
        {5, "Learn Python", 2, false, "2026-11-15"},
        {2, "Prepare physics report", 3, false, "2026-11-10"},
        {8, "Learn C++", 1, false, "2026-11-20"},
        {1, "Finish C++ project", 1, true, "2026-11-25"},
        {4, "Read mathematics book", 4, false, "2026-12-01"}
    };
}

// Случайный набор: ID 1..n в случайном порядке, приоритеты 1–5,
// названия со смесью регистров и кириллицей, сроки в декабре.
static std::vector<Task> createRandomTasks(int n, unsigned seed) {
    std::mt19937 gen(seed);
    const char* names[] = {
        "Прочитать книгу", "прочитать книгу", "Посмотреть фильм", "Пройти игру",
        "Learn C++", "learn c++", "Ёлка", "Яблоко", "арбуз", "Борщ", "task"
    };

    std::vector<Task> tasks;
    for (int i = 1; i <= n; ++i) {
        Task t;
        t.id = i;
        t.name = names[gen() % 11];
        t.priority = 1 + static_cast<int>(gen() % 5);

        int day = 1 + static_cast<int>(gen() % 28);
        t.deadline = std::string("2026-12-") + (day < 10 ? "0" : "") + std::to_string(day);

        tasks.push_back(t);
    }

    // Перемешиваем порядок
    for (int i = n - 1; i > 0; --i) {
        std::swap(tasks[i], tasks[gen() % (i + 1)]);
    }

    return tasks;
}

using SortFunction = void (*)(std::vector<Task>&, SortField);
using SortFunctionOrdered = void (*)(std::vector<Task>&, SortField, SortOrder);

static const SortField FIELDS[] = {
    SortField::ID, SortField::PRIORITY, SortField::DEADLINE, SortField::NAME
};

static const char* fieldName(SortField f) {
    switch (f) {
        case SortField::ID: return "ID";
        case SortField::PRIORITY: return "priority";
        case SortField::DEADLINE: return "deadline";
        case SortField::NAME: return "name";
    }
    return "";
}

// --------------------------------------------------
// Тесты
// --------------------------------------------------

static void testBasic(const std::string& algorithm, SortFunction sortFunction) {
    for (SortField field : FIELDS) {
        std::vector<Task> tasks = createTestTasks();

        sortFunction(tasks, field);

        check(tasks.size() == 5 && isSorted(tasks, field),
              algorithm + ": sorted by " + fieldName(field));
    }
}

static void testEdgeSizes(const std::string& algorithm, SortFunction sortFunction) {
    std::vector<Task> empty;
    sortFunction(empty, SortField::PRIORITY);
    check(empty.empty(), algorithm + ": empty vector");

    std::vector<Task> one = {makeTask(7, "Одна", 3, "2026-12-01")};
    sortFunction(one, SortField::NAME);
    check(one.size() == 1 && one[0].id == 7, algorithm + ": one element");

    std::vector<Task> two = {makeTask(2, "b", 1, "2026-12-02"),
                             makeTask(1, "a", 1, "2026-12-01")};
    sortFunction(two, SortField::NAME);
    check(two[0].id == 1 && two[1].id == 2, algorithm + ": two elements");
}

static void testPatterns(const std::string& algorithm, SortFunction sortFunction) {
    const int n = 300;

    // Уже отсортированные по приоритету и ID
    std::vector<Task> sortedInput;
    for (int i = 1; i <= n; ++i) {
        sortedInput.push_back(makeTask(i, "Задача", 1 + (i - 1) / 60, "2026-12-01"));
    }
    std::vector<Task> a = sortedInput;
    sortFunction(a, SortField::PRIORITY);
    check(sameOrder(a, sortedInput), algorithm + ": already sorted input unchanged");

    // Обратный порядок
    std::vector<Task> reversed(sortedInput.rbegin(), sortedInput.rend());
    sortFunction(reversed, SortField::PRIORITY);
    check(sameOrder(reversed, sortedInput), algorithm + ": reversed input");

    // Все приоритеты равны: порядок определяется только ID
    std::vector<Task> equal;
    for (int i = n; i >= 1; --i) {
        equal.push_back(makeTask(i, "Задача", 3, "2026-12-01"));
    }
    sortFunction(equal, SortField::PRIORITY);
    bool byId = true;
    for (int i = 0; i < n; ++i) {
        if (equal[i].id != i + 1) byId = false;
    }
    check(byId, algorithm + ": equal priorities ordered by ID");

    // Одинаковые названия, разный регистр: порядок по ID
    std::vector<Task> sameNames = {
        makeTask(3, "КНИГА", 1, "2026-12-01"),
        makeTask(1, "книга", 1, "2026-12-01"),
        makeTask(2, "Книга", 1, "2026-12-01")
    };
    sortFunction(sameNames, SortField::NAME);
    check(sameNames[0].id == 1 && sameNames[1].id == 2 && sameNames[2].id == 3,
          algorithm + ": same name in different case ordered by ID");
}

static void testCyrillicNames(const std::string& algorithm, SortFunction sortFunction) {
    std::vector<Task> tasks = {
        makeTask(1, "Яблоко", 1, "2026-12-01"),
        makeTask(2, "арбуз", 1, "2026-12-01"),
        makeTask(3, "Борщ", 1, "2026-12-01"),
        makeTask(4, "банан", 1, "2026-12-01"),
        makeTask(5, "Банан", 1, "2026-12-01")
    };

    sortFunction(tasks, SortField::NAME);

    const int expected[] = {2, 4, 5, 3, 1};
    bool ok = true;
    for (int i = 0; i < 5; ++i) {
        if (tasks[i].id != expected[i]) ok = false;
    }

    check(ok, algorithm + ": Cyrillic names sorted ignoring case");
}

static void testRandom(const std::string& algorithm, SortFunction sortFunction,
                       int n, unsigned seed) {
    for (SortField field : FIELDS) {
        std::vector<Task> original = createRandomTasks(n, seed);
        std::vector<Task> tasks = original;

        sortFunction(tasks, field);

        check(isSorted(tasks, field) && samePermutation(original, tasks),
              algorithm + ": " + std::to_string(n) + " random tasks by " + fieldName(field));
    }
}

static void testAlgorithmsAgree() {
    for (SortField field : FIELDS) {
        std::vector<Task> original = createRandomTasks(400, 7);

        std::vector<Task> q = original;
        std::vector<Task> i = original;
        std::vector<Task> m = original;

        quickSort(q, field);
        insertionSort(i, field);
        mergeSort(m, field);

        check(sameOrder(q, i) && sameOrder(i, m),
              std::string("All three algorithms give the same order by ") + fieldName(field));
    }
}

static void testTopN() {
    std::vector<Task> tasks = createTestTasks();
    std::vector<Task> original = tasks;

    std::vector<Task> top3 = getTopNByPriority(tasks, 3);
    check(top3.size() == 3 && top3[0].id == 1 && top3[1].id == 8 && top3[2].id == 5,
          "Top-N: first three by priority, ties by ID");

    check(getTopNByPriority(tasks, 100).size() == tasks.size(), "Top-N: N greater than size");
    check(getTopNByPriority(tasks, 5).size() == 5, "Top-N: N equals size");
    check(getTopNByPriority(tasks, 1).size() == 1 && getTopNByPriority(tasks, 1)[0].id == 1,
          "Top-N: N = 1");
    check(getTopNByPriority(tasks, 0).empty(), "Top-N: N = 0");
    check(getTopNByPriority(tasks, -1).empty(), "Top-N: negative N");
    check(getTopNByPriority({}, 3).empty(), "Top-N: empty list");

    check(sameOrder(tasks, original), "Top-N: original vector is not modified");

    // Одинаковые приоритеты: берутся задачи с меньшими ID
    std::vector<Task> equal;
    for (int i = 10; i >= 1; --i) equal.push_back(makeTask(i, "Задача", 2, "2026-12-01"));
    std::vector<Task> topEqual = getTopNByPriority(equal, 3);
    check(topEqual.size() == 3 && topEqual[0].id == 1 && topEqual[1].id == 2 && topEqual[2].id == 3,
          "Top-N: equal priorities, smallest IDs first");

    // Большой набор: результат совпадает с началом полной сортировки
    std::vector<Task> big = createRandomTasks(1000, 11);
    std::vector<Task> sortedBig = big;
    mergeSort(sortedBig, SortField::PRIORITY);
    std::vector<Task> top50 = getTopNByPriority(big, 50);
    bool same = top50.size() == 50;
    for (size_t i = 0; same && i < 50; ++i) {
        if (top50[i].id != sortedBig[i].id) same = false;
    }
    check(same, "Top-N: 50 of 1000 equals prefix of full sort");
}


// Сортировка по убыванию: порядок обратен возрастающему (включая тай-брейк по id).
static void testDescending() {
    struct Alg { const char* name; SortFunctionOrdered fn; };
    const Alg algs[] = {{"Quick Sort", quickSort}, {"Insertion Sort", insertionSort},
                        {"Merge Sort", mergeSort}};

    for (SortField field : FIELDS) {
        std::vector<Task> original = createRandomTasks(500, 31);

        std::vector<Task> asc = original;
        mergeSort(asc, field, SortOrder::ASC);
        std::vector<Task> expected(asc.rbegin(), asc.rend());

        for (const Alg& alg : algs) {
            std::vector<Task> desc = original;
            alg.fn(desc, field, SortOrder::DESC);
            check(sameOrder(desc, expected) && samePermutation(original, desc),
                  std::string(alg.name) + ": descending by " + fieldName(field));

            std::vector<Task> ascAgain = original;
            alg.fn(ascAgain, field, SortOrder::ASC);
            check(sameOrder(ascAgain, asc),
                  std::string(alg.name) + ": explicit ASC equals default by " + fieldName(field));
        }
    }

    std::vector<Task> empty;
    quickSort(empty, SortField::ID, SortOrder::DESC);
    mergeSort(empty, SortField::ID, SortOrder::DESC);
    insertionSort(empty, SortField::ID, SortOrder::DESC);
    check(empty.empty(), "Descending: empty vector");

    std::vector<Task> one = {makeTask(1, "A", 1, "2026-12-01")};
    mergeSort(one, SortField::NAME, SortOrder::DESC);
    check(one.size() == 1 && one[0].id == 1, "Descending: single element");
}

// Неудачные данные для быстрой сортировки: глубокая рекурсия не должна падать.
static void testQuickSortWorstCases() {
    const int n = 60000;
    std::vector<Task> sortedData, reversedData, equalData;
    for (int i = 1; i <= n; ++i) {
        sortedData.push_back(makeTask(i, "T", 3, "2026-12-01"));
        reversedData.push_back(makeTask(n - i + 1, "T", 3, "2026-12-01"));
        equalData.push_back(makeTask(i, "T", 3, "2026-12-01"));
    }

    quickSort(sortedData, SortField::ID);
    quickSort(reversedData, SortField::ID);
    quickSort(equalData, SortField::PRIORITY);
    check(isSorted(sortedData, SortField::ID), "Quick Sort: 60000 sorted elements");
    check(isSorted(reversedData, SortField::ID), "Quick Sort: 60000 reversed elements");
    check(isSorted(equalData, SortField::PRIORITY),
          "Quick Sort: 60000 equal priorities (ordered by id)");

    // Merge sort: стабильность не требуется, но результат должен быть упорядочен
    std::vector<Task> big = createRandomTasks(20000, 5);
    mergeSort(big, SortField::NAME);
    check(isSorted(big, SortField::NAME), "Merge Sort: 20000 random by name (shared buffer)");
}

int main() {
    std::cout << "=== SORTING MODULE TEST ===\n\n";

    struct Algorithm {
        const char* name;
        SortFunction function;
        int randomSize;
    };

    const Algorithm algorithms[] = {
        {"Quick Sort", quickSort, 3000},
        {"Insertion Sort", insertionSort, 1500},
        {"Merge Sort", mergeSort, 3000}
    };

    for (const Algorithm& algorithm : algorithms) {
        testBasic(algorithm.name, algorithm.function);
        testEdgeSizes(algorithm.name, algorithm.function);
        testPatterns(algorithm.name, algorithm.function);
        testCyrillicNames(algorithm.name, algorithm.function);
        testRandom(algorithm.name, algorithm.function, algorithm.randomSize, 2026);
    }

    testAlgorithmsAgree();
    testDescending();
    testQuickSortWorstCases();
    testTopN();

    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll sorting tests passed!\n";
        return 0;
    }

    return 1;
}
