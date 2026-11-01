#include "filters.h"

// Фильтрация по статусу
std::vector<Task> filterByStatus(
    const std::vector<Task>& tasks,
    bool status
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (task.status == status) {
            result.push_back(task);
        }
    }

    return result;
}


// Фильтрация по диапазону приоритетов
std::vector<Task> filterByPriority(
    const std::vector<Task>& tasks,
    int minPriority,
    int maxPriority
) {
    std::vector<Task> result;

    if (minPriority < 1 || maxPriority > 5 ||
        minPriority > maxPriority) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.priority >= minPriority &&
            task.priority <= maxPriority) {
            result.push_back(task);
        }
    }

    return result;
}


// Фильтрация по диапазону дат
std::vector<Task> filterByDeadlineRange(
    const std::vector<Task>& tasks,
    const std::string& from,
    const std::string& to
) {
    std::vector<Task> result;

    if (from > to) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.deadline >= from &&
            task.deadline <= to) {
            result.push_back(task);
        }
    }

    return result;
}


// Поиск просроченных невыполненных задач
std::vector<Task> filterOverdue(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline < today) {
            result.push_back(task);
        }
    }

    return result;
}


// Поиск невыполненных задач со сроком сегодня
std::vector<Task> filterDueToday(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline == today) {
            result.push_back(task);
        }
    }

    return result;
}


// Комбинированная фильтрация
std::vector<Task> filterTasks(
    const std::vector<Task>& tasks,
    const TaskFilters& filters
) {
    std::vector<Task> result;

    // Проверяем корректность критериев
    if (filters.usePriority &&
        (filters.minPriority < 1 ||
         filters.maxPriority > 5 ||
         filters.minPriority > filters.maxPriority)) {
        return result;
    }

    if (filters.useDeadlineRange &&
        filters.deadlineFrom > filters.deadlineTo) {
        return result;
    }

    for (const Task& task : tasks) {

        // Проверка статуса
        if (filters.useStatus &&
            task.status != filters.status) {
            continue;
        }

        // Проверка приоритета
        if (filters.usePriority &&
            (task.priority < filters.minPriority ||
             task.priority > filters.maxPriority)) {
            continue;
        }

        // Проверка срока
        if (filters.useDeadlineRange &&
            (task.deadline < filters.deadlineFrom ||
             task.deadline > filters.deadlineTo)) {
            continue;
        }

        result.push_back(task);
    }

    return result;
}