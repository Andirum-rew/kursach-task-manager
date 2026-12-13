#include <utility>
#include "sorting.h"

#include <string>

#include "text_utils.h"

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
            // Без копирования строк: UTF-8, латиница и кириллица
            // без учёта регистра.
            int cmp = compareNoCase(a.name, b.name);

            if (cmp != 0) {
                return cmp < 0;
            }
            return a.id < b.id;
        }
    }

    return false;
}


// Ключ сортировки: поле и направление.
// При DESC порядок меняется целиком, включая тай-брейк по id,
// поэтому результат всегда однозначен.
namespace {

struct SortKey {
    SortField field;
    SortOrder order;
};

bool before(const Task& a, const Task& b, const SortKey& key) {
    return key.order == SortOrder::ASC
        ? taskLess(a, b, key.field)
        : taskLess(b, a, key.field);
}

// QUICK SORT

int partition(std::vector<Task>& tasks, int low, int high,
              const SortKey& key) {
    // Медиана трёх: первый, средний и последний элементы.
    int middle = low + (high - low) / 2;

    if (before(tasks[middle], tasks[low], key)) {
        std::swap(tasks[low], tasks[middle]);
    }
    if (before(tasks[high], tasks[low], key)) {
        std::swap(tasks[low], tasks[high]);
    }
    if (before(tasks[high], tasks[middle], key)) {
        std::swap(tasks[middle], tasks[high]);
    }

    // Медиана в середине; переносим её в конец для разбиения Ломуто.
    std::swap(tasks[middle], tasks[high]);

    // Опорный элемент — индекс, а не копия: swap'ы внутри цикла
    // не затрагивают позицию high, поэтому tasks[high] не меняется.
    const Task& pivot = tasks[high];

    int i = low - 1;
    for (int j = low; j < high; j++) {
        if (before(tasks[j], pivot, key)) {
            i++;
            std::swap(tasks[i], tasks[j]);
        }
    }

    std::swap(tasks[i + 1], tasks[high]);
    return i + 1;
}

// Рекурсия идёт только в меньшую часть, большая обрабатывается циклом.
// Глубина стека не превышает log2(n) даже на неудачных данных.
void quickSortRecursive(std::vector<Task>& tasks, int low, int high,
                        const SortKey& key) {
    while (low < high) {
        int p = partition(tasks, low, high, key);

        if (p - low < high - p) {
            quickSortRecursive(tasks, low, p - 1, key);
            low = p + 1;
        } else {
            quickSortRecursive(tasks, p + 1, high, key);
            high = p - 1;
        }
    }
}

// MERGE SORT

// buffer — общий вспомогательный массив длиной n, создаётся один раз.
void merge(std::vector<Task>& tasks, std::vector<Task>& buffer,
           int left, int middle, int right, const SortKey& key) {
    // Уже упорядочено: слияние не нужно (ускоряет почти отсортированные данные).
    if (!before(tasks[middle + 1], tasks[middle], key)) {
        return;
    }

    for (int i = left; i <= middle; i++) {
        buffer[i] = tasks[i];
    }

    int i = left;
    int j = middle + 1;
    int k = left;

    while (i <= middle && j <= right) {
        if (!before(tasks[j], buffer[i], key)) {
            tasks[k++] = buffer[i++];
        } else {
            tasks[k++] = tasks[j++];
        }
    }

    // Остаток правой части уже на своём месте.
    while (i <= middle) {
        tasks[k++] = buffer[i++];
    }
}

void mergeSortRecursive(std::vector<Task>& tasks, std::vector<Task>& buffer,
                        int left, int right, const SortKey& key) {
    if (left >= right) {
        return;
    }

    int middle = left + (right - left) / 2;

    mergeSortRecursive(tasks, buffer, left, middle, key);
    mergeSortRecursive(tasks, buffer, middle + 1, right, key);
    merge(tasks, buffer, left, middle, right, key);
}

} // namespace

void quickSort(std::vector<Task>& tasks, SortField field, SortOrder order) {
    if (tasks.empty()) {
        return;
    }
    quickSortRecursive(tasks, 0, static_cast<int>(tasks.size()) - 1,
                       SortKey{field, order});
}

// INSERTION SORT

void insertionSort(std::vector<Task>& tasks, SortField field,
                   SortOrder order) {
    const SortKey key{field, order};

    for (int i = 1; i < static_cast<int>(tasks.size()); i++) {
        Task current = tasks[i];

        int j = i - 1;
        while (j >= 0 && before(current, tasks[j], key)) {
            tasks[j + 1] = tasks[j];
            j--;
        }
        tasks[j + 1] = current;
    }
}

void mergeSort(std::vector<Task>& tasks, SortField field, SortOrder order) {
    if (tasks.size() < 2) {
        return;
    }

    std::vector<Task> buffer(tasks.size());
    mergeSortRecursive(tasks, buffer, 0, static_cast<int>(tasks.size()) - 1,
                       SortKey{field, order});
}


// Версии без направления сохраняют прежний интерфейс (по возрастанию).
void quickSort(std::vector<Task>& tasks, SortField field) {
    quickSort(tasks, field, SortOrder::ASC);
}

void insertionSort(std::vector<Task>& tasks, SortField field) {
    insertionSort(tasks, field, SortOrder::ASC);
}

void mergeSort(std::vector<Task>& tasks, SortField field) {
    mergeSort(tasks, field, SortOrder::ASC);
}

// Get N tasks with the highest priority using full sorting.
std::vector<Task> getTopNByPriority(
    const std::vector<Task>& tasks,
    int n
) {
    // If N is zero or negative, return an empty vector.
    if (n <= 0 || tasks.empty()) {
        return {};
    }

    // Create a copy to preserve the original task list.
    std::vector<Task> sortedTasks = tasks;

    // Sort tasks by priority.
    // Priority 1 is the highest, priority 5 is the lowest.
    quickSort(sortedTasks, SortField::PRIORITY);

    // If N is greater than the number of tasks,
    // return all available tasks.
    if (n > static_cast<int>(sortedTasks.size())) {
        n = static_cast<int>(sortedTasks.size());
    }

    // Copy the first N tasks into the result.
    return std::vector<Task>(
        sortedTasks.begin(),
        sortedTasks.begin() + n
    );
}