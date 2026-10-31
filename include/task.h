
#pragma once

#include <string>

// Структура одной задачи
struct Task {
    int id = 0;

    std::string name;

    int priority = 3;

    bool status = false;

    std::string deadline;
};
