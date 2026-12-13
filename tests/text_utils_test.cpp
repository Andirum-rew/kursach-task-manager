#include "text_utils.h"
#include "search.h"
#include "sorting.h"
#include "filters.h"

#include <iostream>
#include <string>
#include <vector>

static int failed = 0;

static void check(bool ok, const std::string& name) {
    std::cout << (ok ? "[OK] " : "[FAIL] ") << name << '\n';
    if (!ok) ++failed;
}

int main() {
    std::cout << "=== TEXT UTILS / CYRILLIC TEST ===\n\n";

    // Приведение к нижнему регистру
    check(toLowerUtf8("ПРОЧИТАТЬ Книгу") == "прочитать книгу", "lower: Cyrillic");
    check(toLowerUtf8("Ёлка") == "ёлка", "lower: Yo");
    check(toLowerUtf8("Learn C++ 123") == "learn c++ 123", "lower: ASCII");
    check(toLowerUtf8("Книга Book") == "книга book", "lower: mixed");
    check(toLowerUtf8("") == "", "lower: empty");
    check(toLowerUtf8("日本語") == "日本語", "lower: other scripts unchanged");

    // Сравнение
    check(compareNoCase("Книга", "книга") == 0, "compare: equal ignoring case");
    check(compareNoCase("Арбуз", "бабочка") < 0, "compare: А < б");
    check(compareNoCase("яблоко", "Ёж") < 0, "compare: я < ё (ё после я)");
    check(compareNoCase("abc", "abcd") < 0, "compare: prefix is smaller");
    check(equalsNoCase("ФИЛЬМЫ", "фильмы"), "equalsNoCase");
    check(containsNoCase("Прочитать КНИГУ", "книгу"), "contains: Cyrillic");
    check(trim("  тест \t\n") == "тест", "trim");

    // Поиск
    std::vector<Task> tasks = {
        {1, "Прочитать книгу", 2, false, "2026-12-14"},
        {2, "Посмотреть фильм", 3, false, "2026-12-15"},
        {3, "Пройти игру", 4, false, "2026-12-16"}
    };

    check(searchTasksByName(tasks, "КНИГУ").size() == 1, "linear search: uppercase Cyrillic query");
    check(searchTasksByName(tasks, "прочитать").size() == 1, "linear search: lowercase vs capital");

    // Сортировка по названию и бинарный поиск вместе
    std::vector<Task> names = {
        {1, "Яблоко", 1, false, "2026-12-01"},
        {2, "арбуз", 1, false, "2026-12-01"},
        {3, "Борщ", 1, false, "2026-12-01"},
        {4, "банан", 1, false, "2026-12-01"},
        {5, "Банан", 1, false, "2026-12-01"}
    };

    std::vector<Task> q = names, i = names, m = names;
    quickSort(q, SortField::NAME);
    insertionSort(i, SortField::NAME);
    mergeSort(m, SortField::NAME);

    // арбуз, банан(id4), Банан(id5), Борщ, Яблоко
    const int expected[] = {2, 4, 5, 3, 1};
    bool sortOk = true;
    for (int k = 0; k < 5; ++k) {
        if (q[k].id != expected[k] || i[k].id != expected[k] || m[k].id != expected[k]) {
            sortOk = false;
        }
    }
    check(sortOk, "sort by name: Cyrillic, case-insensitive, same result for all algorithms");

    check(binarySearchByName(q, "ЯБЛОКО") == 4, "binary search: uppercase Cyrillic");
    check(binarySearchByName(q, "борщ") == 3, "binary search: lowercase Cyrillic");
    check(binarySearchByName(q, "груша") == -1, "binary search: missing");

    // Теги без учёта регистра
    std::vector<Task> tagged = {
        {1, "A", 1, false, "2026-12-01", {"Книги", "Личное"}},
        {2, "B", 1, false, "2026-12-01", {"Фильмы"}}
    };

    check(filterByTags(tagged, {"книги"}).size() == 1, "tags: case-insensitive match");
    check(filterByTags(tagged, {"КНИГИ", "личное"}, true).size() == 1, "tags: AND, case-insensitive");
    check(filterByTags(tagged, {"игры", "ФИЛЬМЫ"}, false).size() == 1, "tags: OR, case-insensitive");

    std::cout << '\n' << (failed == 0 ? "All text utils tests passed!\n" : "Some tests failed.\n");
    return failed == 0 ? 0 : 1;
}
