// Расширенный бенчмарк алгоритмов поиска, сортировки и Top-N.
// Сценарии: случайные / уже отсортированные / обратно отсортированные данные,
// сортировка по приоритету, названию и сроку, поиск в начале / середине / конце
// и поиск отсутствующего элемента, Top-N для N = 1, 10, 100, 1000
// (полная сортировка и BST Role B, оригинальный и исправленный варианты).
//
// Результат: bench/results/benchmark_results.csv и bench/results/topn_results.csv
// Сборка: cmake --build build --target benchmark (Release!)

#include "task.h"
#include "search.h"
#include "sorting.h"
#include "bst.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

const std::vector<int> SIZES = {100, 500, 1000, 5000, 10000, 50000};
const std::vector<int> TOP_N = {1, 10, 100, 1000};
const int SEARCH_REPETITIONS = 1000;

int sortRepetitions(int size) {
    if (size <= 500) return 30;
    if (size <= 1000) return 10;
    if (size <= 5000) return 3;
    if (size <= 10000) return 2;
    return 1;
}

int bstRepetitions(int size) {
    if (size <= 1000) return 5;
    if (size <= 10000) return 2;
    return 1;
}

double microseconds(Clock::duration d) {
    return std::chrono::duration<double, std::micro>(d).count();
}

std::vector<Task> generateTasks(int size, unsigned seed = 42u) {
    std::vector<Task> tasks;
    tasks.reserve(size);

    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> priorityDistribution(1, 5);
    std::uniform_int_distribution<int> dayDistribution(1, 28);
    std::bernoulli_distribution doneDistribution(0.3);

    for (int i = 0; i < size; ++i) {
        Task task;
        task.id = i + 1;

        std::ostringstream name;
        name << "Task_" << std::setw(6) << std::setfill('0') << task.id;
        task.name = name.str();

        task.priority = priorityDistribution(generator);
        task.status = doneDistribution(generator);

        std::ostringstream deadline;
        deadline << "2026-12-" << std::setw(2) << std::setfill('0')
                 << dayDistribution(generator);
        task.deadline = deadline.str();

        task.tags = {"bench"};
        tasks.push_back(task);
    }

    return tasks;
}

std::vector<Task> shuffled(const std::vector<Task>& tasks, unsigned seed) {
    std::vector<Task> result = tasks;
    std::mt19937 generator(seed);
    std::shuffle(result.begin(), result.end(), generator);
    return result;
}

// Паттерн входных данных для сортировки.
std::vector<Task> makePattern(const std::vector<Task>& base, SortField field,
                              const std::string& pattern) {
    std::vector<Task> data = base;
    if (pattern == "random") {
        return data;  // данные перемешаны при генерации
    }

    mergeSort(data, field, SortOrder::ASC);

    if (pattern == "sorted") {
        return data;
    }

    std::reverse(data.begin(), data.end());  // "reversed"
    return data;
}

// Исправленный вариант BST Role B: проверка дубликата id за O(1).
// Смысл замера — показать стоимость исходной проверки (обход всего дерева).
class PatchedBST {
public:
    ~PatchedBST() { destroy(root); }

    bool insert(const Task& task) {
        if (!ids.insert(task.id).second) return false;
        root = insertNode(root, task);
        ++count;
        return true;
    }

    std::vector<Task> topN(int n) const {
        std::vector<Task> out;
        out.reserve(n);
        collect(root, n, out);
        return out;
    }

private:
    struct Node {
        Task task;
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const Task& t) : task(t) {}
    };

    static bool less(const Task& a, const Task& b) {
        if (a.priority != b.priority) return a.priority < b.priority;
        return a.id < b.id;
    }

    Node* insertNode(Node* node, const Task& t) {
        if (!node) return new Node(t);
        if (less(t, node->task)) {
            node->left = insertNode(node->left, t);
        } else {
            node->right = insertNode(node->right, t);
        }
        return node;
    }

    static void collect(Node* node, int n, std::vector<Task>& out) {
        if (!node || static_cast<int>(out.size()) >= n) return;
        collect(node->left, n, out);
        if (static_cast<int>(out.size()) < n) out.push_back(node->task);
        collect(node->right, n, out);
    }

    static void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* root = nullptr;
    int count = 0;
    std::unordered_set<int> ids;
};

struct Row {
    std::string category;
    std::string algorithm;
    std::string field;
    std::string pattern;
    int size = 0;
    int n = 0;
    int repetitions = 0;
    double averageUs = 0.0;
};

bool isSortedCorrectly(const std::vector<Task>& tasks, SortField field) {
    for (size_t i = 1; i < tasks.size(); ++i) {
        const Task& a = tasks[i - 1];
        const Task& b = tasks[i];
        switch (field) {
            case SortField::PRIORITY:
                if (a.priority > b.priority) return false;
                break;
            case SortField::NAME:
                if (a.name > b.name) return false;
                break;
            case SortField::DEADLINE:
                if (a.deadline > b.deadline) return false;
                break;
            default:
                if (a.id > b.id) return false;
                break;
        }
    }
    return true;
}

void benchmarkSearch(std::vector<Row>& rows, int size) {
    std::vector<Task> tasks = shuffled(generateTasks(size), 7u);
    std::vector<Task> byName = tasks;
    mergeSort(byName, SortField::NAME, SortOrder::ASC);

    struct Query {
        std::string label;
        std::string text;
    };
    const std::vector<Query> queries = {
        {"first", byName.front().name},
        {"middle", byName[byName.size() / 2].name},
        {"last", byName.back().name},
        {"missing", "Task_999999"},
    };

    for (const auto& query : queries) {
        // Линейный поиск — по неотсортированному списку.
        auto start = Clock::now();
        for (int r = 0; r < SEARCH_REPETITIONS; ++r) {
            volatile size_t found = searchTasksByName(tasks, query.text).size();
            (void)found;
        }
        auto end = Clock::now();
        rows.push_back({"Search", "Linear", "name", query.label, size, size,
                        SEARCH_REPETITIONS,
                        microseconds(end - start) / SEARCH_REPETITIONS});

        // Бинарный поиск — по списку, отсортированному по названию.
        start = Clock::now();
        for (int r = 0; r < SEARCH_REPETITIONS; ++r) {
            volatile int index = binarySearchByName(byName, query.text);
            (void)index;
        }
        end = Clock::now();
        rows.push_back({"Search", "Binary", "name", query.label, size, size,
                        SEARCH_REPETITIONS,
                        microseconds(end - start) / SEARCH_REPETITIONS});
    }
}

void benchmarkSorting(std::vector<Row>& rows, int size) {
    std::vector<Task> base = generateTasks(size);
    const int repetitions = sortRepetitions(size);

    struct Field {
        std::string label;
        SortField value;
    };
    const std::vector<Field> fields = {
        {"priority", SortField::PRIORITY},
        {"name", SortField::NAME},
        {"deadline", SortField::DEADLINE},
    };

    for (const auto& field : fields) {
        for (const std::string& pattern : {"random", "sorted", "reversed"}) {
            std::vector<Task> input = makePattern(base, field.value, pattern);

            struct Algorithm {
                std::string label;
                void (*fn)(std::vector<Task>&, SortField, SortOrder);
            };
            const std::vector<Algorithm> algorithms = {
                {"QuickSort", quickSort},
                {"InsertionSort", insertionSort},
                {"MergeSort", mergeSort},
            };

            for (const auto& algorithm : algorithms) {
                std::vector<Task> work = input;

                auto start = Clock::now();
                for (int r = 0; r < repetitions; ++r) {
                    work = input;
                    algorithm.fn(work, field.value, SortOrder::ASC);
                }
                auto end = Clock::now();

                if (!isSortedCorrectly(work, field.value)) {
                    std::cerr << "WRONG SORT: " << algorithm.label << " "
                              << field.label << " " << pattern << " " << size
                              << "\n";
                }

                rows.push_back({"Sorting", algorithm.label, field.label, pattern,
                                size, size, repetitions,
                                microseconds(end - start) / repetitions});
            }
        }
    }
}

void benchmarkTopN(std::vector<Row>& rows, int size) {
    std::vector<Task> base = generateTasks(size);
    std::vector<Task> input = shuffled(base, 11u);  // порядок как в реальном списке
    const int sortReps = sortRepetitions(size);
    const int bstReps = bstRepetitions(size);

    for (int n : TOP_N) {
        if (n > size) continue;

        // 1. Полная сортировка + выбор первых N.
        auto start = Clock::now();
        for (int r = 0; r < sortReps; ++r) {
            std::vector<Task> work = input;
            quickSort(work, SortField::PRIORITY, SortOrder::ASC);
            volatile size_t taken = static_cast<size_t>(n) < work.size() ? n : work.size();
            (void)taken;
        }
        auto end = Clock::now();
        rows.push_back({"TopN_FullSort", "QuickSort", "priority", "random", size, n,
                        sortReps, microseconds(end - start) / sortReps});

        // 2. BST Role B как есть: построение + запрос.
        start = Clock::now();
        for (int r = 0; r < bstReps; ++r) {
            TaskBST tree(TaskBST::KeyMode::ByPriority);
            for (const auto& task : input) tree.insert(task);
            volatile size_t taken = tree.getTopNByPriority(n).size();
            (void)taken;
        }
        end = Clock::now();
        rows.push_back({"TopN_BST_build", "BST original", "priority", "random", size, n,
                        bstReps, microseconds(end - start) / bstReps});

        // 3. BST с проверкой дубликата за O(1).
        start = Clock::now();
        for (int r = 0; r < bstReps; ++r) {
            PatchedBST tree;
            for (const auto& task : input) tree.insert(task);
            volatile size_t taken = tree.topN(n).size();
            (void)taken;
        }
        end = Clock::now();
        rows.push_back({"TopN_BST_build", "BST patched", "priority", "random", size, n,
                        bstReps, microseconds(end - start) / bstReps});

        // 4. Запрос Top-N по уже построенному дереву.
        const int queryReps = 1000;
        PatchedBST tree;
        for (const auto& task : input) tree.insert(task);
        start = Clock::now();
        for (int r = 0; r < queryReps; ++r) {
            volatile size_t taken = tree.topN(n).size();
            (void)taken;
        }
        end = Clock::now();
        rows.push_back({"TopN_BST_query", "BST patched", "priority", "random", size, n,
                        queryReps, microseconds(end - start) / queryReps});

        // 5. Тот же запрос через полную сортировку (для сравнения).
        start = Clock::now();
        for (int r = 0; r < queryReps; ++r) {
            std::vector<Task> work = input;
            quickSort(work, SortField::PRIORITY, SortOrder::ASC);
            volatile size_t taken = static_cast<size_t>(n) < work.size() ? n : work.size();
            (void)taken;
        }
        end = Clock::now();
        rows.push_back({"TopN_sort_query", "QuickSort", "priority", "random", size, n,
                        queryReps, microseconds(end - start) / queryReps});
    }
}

}  // namespace

int main() {
    std::vector<Row> rows;

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "EXTENDED BENCHMARK\n\n";

    for (int size : SIZES) {
        std::cout << "size = " << size << "\n";

        std::cout << "  search..." << std::flush;
        benchmarkSearch(rows, size);
        std::cout << " ok\n";

        std::cout << "  sorting..." << std::flush;
        benchmarkSorting(rows, size);
        std::cout << " ok\n";

        std::cout << "  top-n..." << std::flush;
        benchmarkTopN(rows, size);
        std::cout << " ok\n";
    }

    std::filesystem::create_directories("bench/results");
    std::ofstream out("bench/results/benchmark_results.csv");
    out << "Category,Algorithm,Field,Pattern,Size,N,Repetitions,AverageTime_us\n";
    for (const auto& row : rows) {
        out << row.category << ',' << row.algorithm << ',' << row.field << ','
            << row.pattern << ',' << row.size << ',' << row.n << ','
            << row.repetitions << ','
            << std::fixed << std::setprecision(4) << row.averageUs << '\n';
    }

    std::cout << "\nDone: " << rows.size() << " measurements\n";
    return 0;
}
