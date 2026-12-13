#include "bst.h"

bool TaskBST::less(const Task& a, const Task& b) const {
    if (mode == KeyMode::ById) return a.id < b.id;
    if (a.priority != b.priority) return a.priority < b.priority;
    return a.id < b.id;
}

TaskBST::~TaskBST() { clear(root); }

TaskBST::Node* TaskBST::insertNode(Node* node, const Task& t, bool& inserted) {
    if (!node) { inserted = true; return new Node(t); }
    if (less(t, node->task)) node->left = insertNode(node->left, t, inserted);
    else if (less(node->task, t)) node->right = insertNode(node->right, t, inserted);
    return node;  // равные ключи — дубликат
}

bool TaskBST::insert(const Task& t) {
    if (index.count(t.id)) return false;      // ID уникален в любом режиме, проверка за O(1)
    bool ins = false;
    root = insertNode(root, t, ins);
    if (ins) { ++count; index.emplace(t.id, t); }
    return ins;
}

TaskBST::Node* TaskBST::removeNode(Node* node, const Task& key, bool& removed) {
    if (!node) return nullptr;
    if (less(key, node->task)) node->left = removeNode(node->left, key, removed);
    else if (less(node->task, key)) node->right = removeNode(node->right, key, removed);
    else {
        removed = true;
        if (!node->left)  { Node* r = node->right; delete node; return r; }  // 0 или 1 потомок
        if (!node->right) { Node* l = node->left;  delete node; return l; }
        Node* s = node->right;                    // 2 потомка: минимум правого поддерева
        while (s->left) s = s->left;
        node->task = s->task;
        bool dummy = false;
        node->right = removeNode(node->right, s->task, dummy);
    }
    return node;
}

TaskBST::Node* TaskBST::findById(Node* node, int id) const {
    if (!node) return nullptr;
    if (node->task.id == id) return node;
    if (mode == KeyMode::ById) return findById(id < node->task.id ? node->left : node->right, id);
    Node* l = findById(node->left, id);           // по приоритету id не упорядочен — обходим
    return l ? l : findById(node->right, id);
}

bool TaskBST::find(int id, Task& result) const {
    auto it = index.find(id);                 // O(1) вместо обхода дерева
    if (it == index.end()) return false;
    result = it->second;
    return true;
}

bool TaskBST::remove(int id) {
    Task t;
    if (!find(id, t)) return false;
    bool removed = false;
    root = removeNode(root, t, removed);
    if (removed) { --count; index.erase(id); }
    return removed;
}

void TaskBST::inorder(Node* node, std::vector<Task>& out) const {
    if (!node) return;
    inorder(node->left, out);
    out.push_back(node->task);
    inorder(node->right, out);
}

std::vector<Task> TaskBST::getAllSorted() const {
    std::vector<Task> r; inorder(root, r); return r;
}

void TaskBST::collectFirstN(Node* node, int n, std::vector<Task>& out) const {
    if (!node || (int)out.size() >= n) return;
    collectFirstN(node->left, n, out);
    if ((int)out.size() < n) out.push_back(node->task);
    collectFirstN(node->right, n, out);
}

// Собственная сортировка слиянием по (priority, id) — для режима ById
static void mergeSortTasks(std::vector<Task>& a, std::vector<Task>& tmp, size_t lo, size_t hi) {
    if (hi - lo < 2) return;
    size_t mid = (lo + hi) / 2;
    mergeSortTasks(a, tmp, lo, mid);
    mergeSortTasks(a, tmp, mid, hi);
    size_t i = lo, j = mid, k = lo;
    auto before = [](const Task& x, const Task& y) {
        return x.priority < y.priority || (x.priority == y.priority && x.id < y.id);
    };
    while (i < mid && j < hi) tmp[k++] = before(a[j], a[i]) ? a[j++] : a[i++];
    while (i < mid) tmp[k++] = a[i++];
    while (j < hi)  tmp[k++] = a[j++];
    for (size_t x = lo; x < hi; ++x) a[x] = tmp[x];
}

std::vector<Task> TaskBST::getTopNByPriority(int n) const {
    std::vector<Task> r;
    if (n <= 0) return r;
    if (mode == KeyMode::ByPriority) { collectFirstN(root, n, r); return r; }
    inorder(root, r);
    std::vector<Task> tmp(r.size());
    mergeSortTasks(r, tmp, 0, r.size());
    if ((int)r.size() > n) r.resize(n);
    return r;
}

void TaskBST::rebuild(const std::vector<Task>& tasks) {
    clear();
    for (const auto& t : tasks) insert(t);
}

void TaskBST::clear(Node* node) {
    if (!node) return;
    clear(node->left); clear(node->right); delete node;
}
void TaskBST::clear() { clear(root); root = nullptr; count = 0; index.clear(); }
