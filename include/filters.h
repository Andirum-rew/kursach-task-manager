/*
#pragma once

#include "task.h"
#include <string>
#include <vector>

// Критерии комбинированной фильтрации
struct TaskFilters {
    bool useStatus = false;
    bool status = false;

    bool usePriority = false;
    int minPriority = 1;
    int maxPriority = 5;

    bool useDeadlineRange = false;
    std::string deadlineFrom;
    std::string deadlineTo;
};

// Фильтрация по статусу
std::vector<Task> filterByStatus(
    const std::vector<Task>& tasks,
    bool status
);

// Фильтрация по диапазону приоритетов
std::vector<Task> filterByPriority(
    const std::vector<Task>& tasks,
    int minPriority,
    int maxPriority
);

// Фильтрация по диапазону дат включительно
std::vector<Task> filterByDeadlineRange(
    const std::vector<Task>& tasks,
    const std::string& from,
    const std::string& to
);

// Просроченные невыполненные задачи
std::vector<Task> filterOverdue(
    const std::vector<Task>& tasks,
    const std::string& today
);

// Невыполненные задачи со сроком сегодня
std::vector<Task> filterDueToday(
    const std::vector<Task>& tasks,
    const std::string& today
);

// Комбинированная фильтрация
std::vector<Task> filterTasks(
    const std::vector<Task>& tasks,
    const TaskFilters& filters
);
*/


#pragma once

#include "task.h"
#include <string>
#include <vector>

// Критерии комбинированной фильтрации
struct TaskFilters {
    bool useStatus = false;
    bool status = false;

    bool usePriority = false;
    int minPriority = 1;
    int maxPriority = 5;

    bool useDeadlineRange = false;
    std::string deadlineFrom;
    std::string deadlineTo;

    // Фильтрация по тегам
    bool useTags = false;
    std::vector<std::string> tags;

    // true  — должны присутствовать все выбранные теги (И)
    // false — должен присутствовать хотя бы один тег (ИЛИ)
    bool matchAllTags = true;
};

// Фильтрация по статусу
std::vector<Task> filterByStatus(
    const std::vector<Task>& tasks,
    bool status
);

// Фильтрация по диапазону приоритетов
std::vector<Task> filterByPriority(
    const std::vector<Task>& tasks,
    int minPriority,
    int maxPriority
);

// Фильтрация по диапазону дат включительно
std::vector<Task> filterByDeadlineRange(
    const std::vector<Task>& tasks,
    const std::string& from,
    const std::string& to
);

// Просроченные невыполненные задачи
std::vector<Task> filterOverdue(
    const std::vector<Task>& tasks,
    const std::string& today
);

// Невыполненные задачи со сроком сегодня
std::vector<Task> filterDueToday(
    const std::vector<Task>& tasks,
    const std::string& today
);

// Фильтрация по тегам
// matchAll = true  — режим И
// matchAll = false — режим ИЛИ
std::vector<Task> filterByTags(
    const std::vector<Task>& tasks,
    const std::vector<std::string>& tags,
    bool matchAll = true
);

// Комбинированная фильтрация
std::vector<Task> filterTasks(
    const std::vector<Task>& tasks,
    const TaskFilters& filters
);