
#include "task.h"
#include "search.h"
#include "sorting.h"

#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <algorithm>

// Размеры тестовых наборов данных
const std::vector<int> SIZES = {
    100, 500, 1000, 5000, 10000, 50000
};

// Количество повторений поиска
const int SEARCH_REPETITIONS = 1000;

int getSortRepetitions(int size) {
    if (size <= 1000)
        return 30;

    if (size <= 10000)
        return 5;

    return 3;
}

// Генерация тестового набора задач
std::vector<Task> generateTasks(int size) {
    std::vector<Task> tasks;

    std::mt19937 generator(42);
    std::uniform_int_distribution<int> priorityDistribution(1, 5);
    std::uniform_int_distribution<int> dayDistribution(1, 28);

    for (int i = 0; i < size; i++) {
        Task task;

        task.id = i + 1;

        std::ostringstream name;
        name << "Task_" << std::setw(6)
             << std::setfill('0') << task.id;

        task.name = name.str();

        task.priority = priorityDistribution(generator);
        task.status = false;

        std::ostringstream deadline;
        deadline << "2026-12-"
                 << std::setw(2) << std::setfill('0')
                 << dayDistribution(generator);

        task.deadline = deadline.str();

        tasks.push_back(task);
    }

    return tasks;
}


// Проверка правильности сортировки по приоритету.
// При одинаковом приоритете задачи должны идти по ID.
bool isCorrectlySorted(const std::vector<Task>& tasks) {

    for (size_t i = 1; i < tasks.size(); i++) {

        if (tasks[i - 1].priority > tasks[i].priority) {
            return false;
        }

        if (tasks[i - 1].priority == tasks[i].priority &&
            tasks[i - 1].id > tasks[i].id) {
            return false;
        }
    }

    return true;
}


// Проверка, что после сортировки все задачи сохранились.
// ID должны быть уникальными и находиться в диапазоне 1..N.
bool containsAllTasks(
    const std::vector<Task>& tasks,
    size_t expectedSize
) {

    if (tasks.size() != expectedSize) {
        return false;
    }

    std::vector<bool> seen(expectedSize + 1, false);

    for (const Task& task : tasks) {

        if (task.id < 1 ||
            task.id > static_cast<int>(expectedSize)) {
            return false;
        }

        if (seen[task.id]) {
            return false;
        }

        seen[task.id] = true;
    }

    return true;
}

// Проверка, что Top-N содержит именно N наиболее приоритетных задач.
bool isCorrectTopN(
    const std::vector<Task>& originalTasks,
    const std::vector<Task>& topTasks
) {
    // Проверяем порядок и отсутствие дубликатов.
    if (!isCorrectlySorted(topTasks)) {
        return false;
    }

    std::vector<bool> selected(originalTasks.size() + 1, false);

    // Проверяем, что все выбранные задачи существуют
    // в исходном наборе и не повторяются.
    for (const Task& task : topTasks) {

        if (task.id < 1 ||
            task.id > static_cast<int>(originalTasks.size())) {
            return false;
        }

        if (selected[task.id]) {
            return false;
        }

        const Task& original = originalTasks[task.id - 1];

        if (original.id != task.id ||
            original.priority != task.priority ||
            original.name != task.name) {
            return false;
        }

        selected[task.id] = true;
    }

    // Если результат пустой, проверка пройдена.
    if (topTasks.empty()) {
        return true;
    }

    // Последняя задача в Top-N — наименее приоритетная
    // среди выбранных.
    const Task& lastSelected = topTasks.back();

    // Проверяем, что ни одна пропущенная задача
    // не имеет приоритета выше последней выбранной.
    for (const Task& task : originalTasks) {

        if (!selected[task.id]) {

            if (task.priority < lastSelected.priority) {
                return false;
            }

            if (task.priority == lastSelected.priority &&
                task.id < lastSelected.id) {
                return false;
            }
        }
    }

    return true;
}

// Проверка результатов линейного и бинарного поиска.
bool isCorrectSearch(
    const std::vector<Task>& linearResult,
    int binaryResult,
    const std::vector<Task>& sortedTasks,
    int expectedId
) {
    // Линейный поиск должен найти ровно одну задачу.
    if (linearResult.size() != 1) {
        return false;
    }

    if (linearResult[0].id != expectedId) {
        return false;
    }

    // Бинарный поиск должен вернуть допустимый индекс.
    if (binaryResult < 0 ||
        binaryResult >= static_cast<int>(sortedTasks.size())) {
        return false;
    }

    // Проверяем ID найденной бинарным поиском задачи.
    if (sortedTasks[binaryResult].id != expectedId) {
        return false;
    }

    return true;
}

// Измерение времени сортировки
double measureSorting(
    const std::vector<Task>& originalTasks,
    void (*sortingFunction)(std::vector<Task>&, SortField),
    int repetitions
) {
    double totalTime = 0;

    for (int i = 0; i < repetitions; i++) {

        // Создаём копию вне измеряемого участка
        std::vector<Task> tasks = originalTasks;

        auto start = std::chrono::high_resolution_clock::now();

        sortingFunction(tasks, SortField::PRIORITY);

        auto end = std::chrono::high_resolution_clock::now();

        if (!isCorrectlySorted(tasks) ||
            !containsAllTasks(tasks, originalTasks.size())) {

            std::cerr << "Sorting correctness error!\n";
            return -1;
        }

        totalTime += std::chrono::duration<double, std::micro>(
            end - start
        ).count();
    }

    return totalTime / repetitions;
}

// Измерение линейного поиска
double measureLinearSearch(
    const std::vector<Task>& tasks,
    const std::string& query
) {
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < SEARCH_REPETITIONS; i++) {
        std::vector<Task> result = searchTasksByName(tasks, query);

        // Используем результат, чтобы не выполнять бесполезные вызовы
        if (!result.empty()) {
            volatile int id = result[0].id;
            (void)id;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();

    return std::chrono::duration<double, std::micro>(
        end - start
    ).count() / SEARCH_REPETITIONS;
}

// Измерение бинарного поиска
double measureBinarySearch(
    const std::vector<Task>& sortedTasks,
    const std::string& query
) {
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < SEARCH_REPETITIONS; i++) {
        volatile int result = binarySearchByName(sortedTasks, query);
        (void)result;
    }

    auto end = std::chrono::high_resolution_clock::now();

    return std::chrono::duration<double, std::micro>(
        end - start
    ).count() / SEARCH_REPETITIONS;
}

// Измерение получения Top-N через полную сортировку
double measureTopN(
    const std::vector<Task>& tasks,
    int n,
    int repetitions
) {
    double totalTime = 0;

    for (int i = 0; i < repetitions; i++) {

        auto start = std::chrono::high_resolution_clock::now();

        std::vector<Task> result = getTopNByPriority(tasks, n);

        auto end = std::chrono::high_resolution_clock::now();

        if (result.size() != static_cast<size_t>(
                std::min(n, static_cast<int>(tasks.size())))) {

            std::cerr << "Top-N size error!\n";
            return -1;
        }

        if (!isCorrectTopN(tasks, result)) {
            std::cerr << "Top-N correctness error!\n";
            return -1;
        }

        totalTime += std::chrono::duration<double, std::micro>(
            end - start
        ).count();

        if (!result.empty()) {
            volatile int id = result[0].id;
            (void)id;
        }
    }

    return totalTime / repetitions;
}

int main() {

    std::ofstream outputFile("performance_results.csv");

    if (!outputFile.is_open()) {
        std::cerr << "Cannot create performance_results.csv\n";
        return 1;
    }

    // Заголовки CSV-файла
    outputFile << "Category,Algorithm,Tasks,Repetitions,AverageTime_us\n";

    std::cout << std::fixed << std::setprecision(3);

    std::cout << "PERFORMANCE TESTING\n\n";

    for (int size : SIZES) {

        std::cout << "Testing " << size << " tasks...\n";

        std::vector<Task> tasks = generateTasks(size);

        int repetitions = getSortRepetitions(size);

        // --------------------------------
        // ПОИСК
        // --------------------------------

        std::string query = tasks[size / 2].name;

        // Для бинарного поиска нужен отсортированный по названию массив
        std::vector<Task> sortedByName = tasks;

        quickSort(sortedByName, SortField::NAME);

        // Отдельная проверка правильности поиска
        // (вне измеряемого участка)
        std::vector<Task> linearResult =
            searchTasksByName(tasks, query);

        int binaryResult =
            binarySearchByName(sortedByName, query);

        if (!isCorrectSearch(
                linearResult,
                binaryResult,
                sortedByName,
                tasks[size / 2].id)) {

            std::cerr << "Search correctness error!\n";
            outputFile.close();
            return 1;
        }

        double linearTime = measureLinearSearch(tasks, query);
        double binaryTime = measureBinarySearch(sortedByName, query);

        outputFile << "Search,Linear," << size << ","
                   << SEARCH_REPETITIONS << ","
                   << linearTime << "\n";

        outputFile << "Search,Binary," << size << ","
                   << SEARCH_REPETITIONS << ","
                   << binaryTime << "\n";

        // --------------------------------
        // СОРТИРОВКА
        // --------------------------------

        double quickTime = measureSorting(
            tasks, quickSort, repetitions
        );

        double insertionTime = measureSorting(
            tasks, insertionSort, repetitions
        );

        double mergeTime = measureSorting(
            tasks, mergeSort, repetitions
        );

        if (quickTime < 0 ||
            insertionTime < 0 ||
            mergeTime < 0) {

            std::cerr << "Sorting test failed. Stop testing.\n";
            outputFile.close();
            return 1;
        }

        outputFile << "Sorting,QuickSort," << size << ","
                   << repetitions << ","
                   << quickTime << "\n";

        outputFile << "Sorting,InsertionSort," << size << ","
                   << repetitions << ","
                   << insertionTime << "\n";

        outputFile << "Sorting,MergeSort," << size << ","
                   << repetitions << ","
                   << mergeTime << "\n";

        // --------------------------------
        // TOP-N
        // --------------------------------

        double topNTime = measureTopN(
            tasks, 10, repetitions
        );

        if (topNTime < 0) {
            std::cerr << "Top-N test failed. Stop testing.\n";
            return 1;
        }

        outputFile << "TopN,FullSort," << size << ","
                   << repetitions << ","
                   << topNTime << "\n";

        std::cout << "  Linear Search:    "
                  << linearTime << " us\n";

        std::cout << "  Binary Search:    "
                  << binaryTime << " us\n";

        std::cout << "  Quick Sort:       "
                  << quickTime << " us\n";

        std::cout << "  Insertion Sort:   "
                  << insertionTime << " us\n";

        std::cout << "  Merge Sort:       "
                  << mergeTime << " us\n";

        std::cout << "  Top-10:           "
                  << topNTime << " us\n\n";
    }

    outputFile.close();

    std::cout << "Testing completed!\n";
    std::cout << "Results saved to performance_results.csv\n";

    return 0;
}