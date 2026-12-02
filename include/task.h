/*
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
*/

#pragma once

#include <string>
#include <vector>

// Структура одной задачи
struct Task {
    int id = 0;

    std::string name;

    int priority = 3;

    bool status = false;

    std::string deadline;

    // Список пользовательских тегов
    std::vector<std::string> tags;
};