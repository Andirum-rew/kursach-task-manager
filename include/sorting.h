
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

// Quick Sort
void quickSort(
    std::vector<Task>& tasks,
    SortField field
);

// Insertion Sort
void insertionSort(
    std::vector<Task>& tasks,
    SortField field
);

// Merge Sort
void mergeSort(
    std::vector<Task>& tasks,
    SortField field
);


// Get N tasks with the highest priority using full sorting.
std::vector<Task> getTopNByPriority(
    const std::vector<Task>& tasks,
    int n
);