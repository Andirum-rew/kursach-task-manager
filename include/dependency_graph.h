#pragma once
// Граф зависимостей задач (Role B). Хранит только ID, не копии Task.
// Ребро A -> B означает: задача A должна быть выполнена РАНЬШЕ задачи B.
#include "task.h"
#include <string>
#include <unordered_map>
#include <vector>

class DependencyGraph {
private:
    std::unordered_map<int, std::vector<int>> adjacencyList;

    bool hasEdge(int fromId, int toId) const;
    bool reachable(int startId, int targetId) const;          // DFS: есть ли путь start -> target
    bool dfsCycle(int v, std::unordered_map<int, int>& color) const;
    void dfsTopo(int v, std::unordered_map<int, int>& color, std::vector<int>& order) const;
    std::vector<int> sortedVertices() const;

public:
    bool addTask(int taskId);                                   // false, если вершина уже есть
    bool removeTask(int taskId);                                // удаляет вершину и все её рёбра
    bool addDependency(int fromId, int toId, std::string& error);
    bool removeDependency(int fromId, int toId, std::string& error);
    bool hasTask(int taskId) const;
    // true, если у задачи есть предшественники или последователи (для ответа 409 при удалении)
    bool hasDependencies(int taskId) const;
    bool hasCycle() const;                                      // DFS, цвета 0/1/2
    bool topologicalSort(std::vector<int>& result, std::string& error) const;
    std::vector<int> getSuccessors(int taskId) const;
    std::vector<int> getPredecessors(int taskId) const;

    // Рекомендованный порядок выполнения с учётом зависимостей И приоритетов:
    // из всех "готовых" задач (предшественники уже выполнены) берётся с наименьшим priority
    // (1 — самый высокий), при равенстве — с меньшим ID. Невыполненные задачи в порядке выполнения.
    bool recommendedOrder(const std::vector<Task>& tasks,
                          std::vector<int>& result, std::string& error) const;
};
