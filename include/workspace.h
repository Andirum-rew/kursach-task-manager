#pragma once
// Данные одного пользователя на сервере (Role B): его задачи, граф зависимостей и сохранение на диск.
//
// Файлы лежат в <dataDir>/users/<id>/:
//   tasks.json         — задачи (формат модуля storage)
//   dependencies.json  — зависимости: {"dependencies":[{"taskId":3,"dependsOn":5}, ...]}
//
// Каждый пользователь работает только со своим экземпляром, поэтому данные разных
// пользователей не пересекаются. Все обращения к полям нужно делать под mutex.
#include "dependency_graph.h"
#include "task.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class UserWorkspace {
public:
    UserWorkspace(const std::string& dataDir, int userId);

    // Загружает задачи и зависимости с диска. Если файлов ещё нет, рабочее пространство пустое.
    bool load(std::string& error);
    bool saveTasks(std::string& error) const;
    bool saveDependencies(std::string& error) const;

    // Задача по id или nullptr.
    Task* findTask(int id);

    // Перестраивает граф: вершины для всех задач, рёбра не сохраняются (используется при замене задач).
    void resetGraph();

    std::mutex mutex;
    std::vector<Task> tasks;
    DependencyGraph graph;

private:
    std::string tasksPath_;
    std::string depsPath_;
};
