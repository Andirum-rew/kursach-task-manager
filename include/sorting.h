
#pragma once

#include "task.h"
#include <vector>

// Available sorting fields
enum class SortField {
    ID,
    PRIORITY,
    DEADLINE,
    NAME
};

// Sort direction. For PRIORITY, ASC puts priority 1 (the highest) first.
enum class SortOrder {
    ASC,
    DESC
};

// Quick Sort
void quickSort(
    std::vector<Task>& tasks,
    SortField field
);

void quickSort(
    std::vector<Task>& tasks,
    SortField field,
    SortOrder order
);

// Insertion Sort
void insertionSort(
    std::vector<Task>& tasks,
    SortField field
);

void insertionSort(
    std::vector<Task>& tasks,
    SortField field,
    SortOrder order
);

// Merge Sort
void mergeSort(
    std::vector<Task>& tasks,
    SortField field
);

void mergeSort(
    std::vector<Task>& tasks,
    SortField field,
    SortOrder order
);


// Get N tasks with the highest priority using full sorting.
std::vector<Task> getTopNByPriority(
    const std::vector<Task>& tasks,
    int n
);
