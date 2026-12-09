#pragma once
#include "task.h"
#include <array>
#include <string>
#include <vector>

struct TaskStatistics {
    int totalTasks = 0;
    int completedTasks = 0;
    int pendingTasks = 0;
    int overdueTasks = 0;
    double completionPercentage = 0.0;
    std::array<int, 5> priorityDistribution{};   // индекс 0 = приоритет 1
};

// today в формате YYYY-MM-DD. Просрочена: не выполнена и deadline < today.
TaskStatistics calculateStatistics(const std::vector<Task>& tasks, const std::string& today);
