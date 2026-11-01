#pragma once

#include "task.h"
#include <string>
#include <vector>

bool validateTask(const Task& task, std::string& error);

bool validateTasks(
    const std::vector<Task>& tasks,
    std::string& error
);

bool loadTasksFromCSV(
    const std::string& path,
    std::vector<Task>& tasks,
    std::string& error
);

bool loadTasksFromJSON(
    const std::string& path,
    std::vector<Task>& tasks,
    std::string& error
);

bool saveTasksToCSV(
    const std::vector<Task>& tasks,
    const std::string& path,
    std::string& error
);

bool saveTasksToJSON(
    const std::vector<Task>& tasks,
    const std::string& path,
    std::string& error
);

bool addTask(
    std::vector<Task>& tasks,
    const Task& task,
    std::string& error
);

bool updateTask(
    std::vector<Task>& tasks,
    int id,
    const Task& updatedTask,
    std::string& error
);

bool deleteTask(
    std::vector<Task>& tasks,
    int id,
    std::string& error
);