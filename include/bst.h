#pragma once
// Собственное бинарное дерево поиска для задач (Role B).
#include "task.h"
#include <unordered_map>
#include <vector>

class TaskBST {
public:
    // ById       — ключ = id (по контракту с Role A)
    // ByPriority — ключ = (priority, id): Top-N это первые N узлов обхода слева направо
    enum class KeyMode { ById, ByPriority };

private:
    struct Node {
        Task task;
        Node* left;
        Node* right;
        explicit Node(const Task& t) : task(t), left(nullptr), right(nullptr) {}
    };

    Node* root = nullptr;
    KeyMode mode;
    int count = 0;
    // Индекс id -> задача: проверка дубликата и поиск по id за O(1) в любом режиме.
    std::unordered_map<int, Task> index;

    bool less(const Task& a, const Task& b) const;
    Node* insertNode(Node* node, const Task& task, bool& inserted);
    Node* removeNode(Node* node, const Task& key, bool& removed);
    Node* findById(Node* node, int id) const;
    Node* findByKey(Node* node, const Task& key) const;
    void inorder(Node* node, std::vector<Task>& out) const;
    void collectFirstN(Node* node, int n, std::vector<Task>& out) const;
    void clear(Node* node);

public:
    explicit TaskBST(KeyMode m = KeyMode::ById) : mode(m) {}
    ~TaskBST();
    TaskBST(const TaskBST&) = delete;
    TaskBST& operator=(const TaskBST&) = delete;

    bool insert(const Task& task);          // false при дубликате ID
    bool remove(int id);
    bool find(int id, Task& result) const;
    std::vector<Task> getAllSorted() const; // в порядке ключа дерева
    std::vector<Task> getTopNByPriority(int n) const; // priority по возрастанию, затем id
    void rebuild(const std::vector<Task>& tasks);     // перестроить из актуального вектора
    void clear();
    int size() const { return count; }
};
