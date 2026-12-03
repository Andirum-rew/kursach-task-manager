#include "statistics.h"

TaskStatistics calculateStatistics(const std::vector<Task>& tasks, const std::string& today) {
    TaskStatistics s;
    for (const auto& t : tasks) {
        ++s.totalTasks;
        if (t.status) ++s.completedTasks;
        else {
            ++s.pendingTasks;
            if (!t.deadline.empty() && t.deadline < today) ++s.overdueTasks;
        }
        if (t.priority >= 1 && t.priority <= 5) ++s.priorityDistribution[t.priority - 1];
    }
    if (s.totalTasks > 0) s.completionPercentage = 100.0 * s.completedTasks / s.totalTasks;
    return s;
}
