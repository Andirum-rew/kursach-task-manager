#include <utility>
#include "sorting.h"

#include <string>
#include <cctype>

// Convert a string to lowercase.
static std::string toLowerCase(const std::string& text) {
    std::string result = text;

    for (char& ch : result) {
        ch = static_cast<char>(
            std::tolower(static_cast<unsigned char>(ch))
        );
    }

    return result;
}


// Compare two tasks using the selected field.
// If the selected fields are equal, compare IDs.
static bool taskLess(
    const Task& a,
    const Task& b,
    SortField field
) {
    switch (field) {
        case SortField::ID:
            return a.id < b.id;

        case SortField::PRIORITY:
            if (a.priority != b.priority) {
                return a.priority < b.priority;
            }
            return a.id < b.id;

        case SortField::DEADLINE:
            if (a.deadline != b.deadline) {
                return a.deadline < b.deadline;
            }
            return a.id < b.id;

        case SortField::NAME: {
            std::string nameA = toLowerCase(a.name);
            std::string nameB = toLowerCase(b.name);

            if (nameA != nameB) {
                return nameA < nameB;
            }
            return a.id < b.id;
        }
    }

    return false;
}


// QUICK SORT

static int partition(
    std::vector<Task>& tasks,
    int low,
    int high,
    SortField field
) {
    Task pivot = tasks[high];

    int i = low - 1;

    for (int j = low; j < high; j++) {
        if (taskLess(tasks[j], pivot, field)) {
            i++;
            std::swap(tasks[i], tasks[j]);
        }
    }

    std::swap(tasks[i + 1], tasks[high]);

    return i + 1;
}


static void quickSortRecursive(
    std::vector<Task>& tasks,
    int low,
    int high,
    SortField field
) {
    if (low < high) {
        int pivotIndex = partition(tasks, low, high, field);

        quickSortRecursive(
            tasks, low, pivotIndex - 1, field
        );

        quickSortRecursive(
            tasks, pivotIndex + 1, high, field
        );
    }
}


void quickSort(
    std::vector<Task>& tasks,
    SortField field
) {
    if (tasks.empty()) {
        return;
    }

    quickSortRecursive(
        tasks,
        0,
        static_cast<int>(tasks.size()) - 1,
        field
    );
}


// INSERTION SORT

void insertionSort(
    std::vector<Task>& tasks,
    SortField field
) {
    for (int i = 1; i < static_cast<int>(tasks.size()); i++) {
        Task key = tasks[i];

        int j = i - 1;

        while (j >= 0 && taskLess(key, tasks[j], field)) {
            tasks[j + 1] = tasks[j];
            j--;
        }

        tasks[j + 1] = key;
    }
}


// MERGE SORT

static void merge(
    std::vector<Task>& tasks,
    int left,
    int middle,
    int right,
    SortField field
) {
    std::vector<Task> leftPart;
    std::vector<Task> rightPart;

    for (int i = left; i <= middle; i++) {
        leftPart.push_back(tasks[i]);
    }

    for (int i = middle + 1; i <= right; i++) {
        rightPart.push_back(tasks[i]);
    }

    int i = 0;
    int j = 0;
    int k = left;

    while (i < static_cast<int>(leftPart.size()) &&
           j < static_cast<int>(rightPart.size())) {

        if (!taskLess(rightPart[j], leftPart[i], field)) {
            tasks[k] = leftPart[i];
            i++;
        }
        else {
            tasks[k] = rightPart[j];
            j++;
        }

        k++;
    }

    while (i < static_cast<int>(leftPart.size())) {
        tasks[k] = leftPart[i];
        i++;
        k++;
    }

    while (j < static_cast<int>(rightPart.size())) {
        tasks[k] = rightPart[j];
        j++;
        k++;
    }
}


static void mergeSortRecursive(
    std::vector<Task>& tasks,
    int left,
    int right,
    SortField field
) {
    if (left >= right) {
        return;
    }

    int middle = left + (right - left) / 2;

    mergeSortRecursive(tasks, left, middle, field);
    mergeSortRecursive(tasks, middle + 1, right, field);

    merge(tasks, left, middle, right, field);
}


void mergeSort(
    std::vector<Task>& tasks,
    SortField field
) {
    if (tasks.empty()) {
        return;
    }

    mergeSortRecursive(
        tasks,
        0,
        static_cast<int>(tasks.size()) - 1,
        field
    );
}
