#include "dependency_graph.h"

// ---- собственная простая сортировка вставками (std::sort запрещён заданием) ----
static void insertionSortInts(std::vector<int>& a) {
    for (size_t i = 1; i < a.size(); ++i) {
        int key = a[i];
        size_t j = i;
        while (j > 0 && a[j - 1] > key) { a[j] = a[j - 1]; --j; }
        a[j] = key;
    }
}

bool DependencyGraph::hasTask(int id) const { return adjacencyList.count(id) > 0; }

bool DependencyGraph::hasDependencies(int id) const {
    if (!hasTask(id)) return false;
    return !adjacencyList.at(id).empty() || !getPredecessors(id).empty();
}

std::vector<int> DependencyGraph::sortedVertices() const {
    std::vector<int> v;
    for (const auto& kv : adjacencyList) v.push_back(kv.first);
    insertionSortInts(v);
    return v;
}

bool DependencyGraph::hasEdge(int f, int t) const {
    auto it = adjacencyList.find(f);
    if (it == adjacencyList.end()) return false;
    for (int x : it->second) if (x == t) return true;
    return false;
}

bool DependencyGraph::addTask(int id) {
    if (hasTask(id)) return false;
    adjacencyList[id] = {};
    return true;
}

bool DependencyGraph::removeTask(int id) {
    if (!hasTask(id)) return false;
    adjacencyList.erase(id);
    for (auto& kv : adjacencyList) {
        auto& v = kv.second;
        for (size_t i = 0; i < v.size();) {
            if (v[i] == id) v.erase(v.begin() + i); else ++i;
        }
    }
    return true;
}

bool DependencyGraph::reachable(int start, int target) const {
    std::unordered_map<int, int> seen;
    std::vector<int> stack{start};
    while (!stack.empty()) {
        int v = stack.back(); stack.pop_back();
        if (v == target) return true;
        if (seen[v]) continue;
        seen[v] = 1;
        auto it = adjacencyList.find(v);
        if (it == adjacencyList.end()) continue;
        for (int n : it->second) if (!seen[n]) stack.push_back(n);
    }
    return false;
}

bool DependencyGraph::addDependency(int f, int t, std::string& error) {
    error.clear();
    if (!hasTask(f) || !hasTask(t)) { error = "Task does not exist in graph"; return false; }
    if (f == t)                      { error = "Self-dependency is not allowed"; return false; }
    if (hasEdge(f, t))               { error = "Dependency already exists"; return false; }
    if (reachable(t, f))             { error = "Dependency would create a cycle"; return false; }
    adjacencyList[f].push_back(t);
    return true;
}

bool DependencyGraph::removeDependency(int f, int t, std::string& error) {
    error.clear();
    if (!hasEdge(f, t)) { error = "Dependency not found"; return false; }
    auto& v = adjacencyList[f];
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i] == t) { v.erase(v.begin() + i); break; }
    return true;
}

// color: 0 — не посещена, 1 — в обработке, 2 — готова
bool DependencyGraph::dfsCycle(int v, std::unordered_map<int, int>& color) const {
    color[v] = 1;
    auto it = adjacencyList.find(v);
    if (it != adjacencyList.end()) {
        for (int n : it->second) {
            if (color[n] == 1) return true;
            if (color[n] == 0 && dfsCycle(n, color)) return true;
        }
    }
    color[v] = 2;
    return false;
}

bool DependencyGraph::hasCycle() const {
    std::unordered_map<int, int> color;
    for (int v : sortedVertices())
        if (color[v] == 0 && dfsCycle(v, color)) return true;
    return false;
}

void DependencyGraph::dfsTopo(int v, std::unordered_map<int, int>& color,
                              std::vector<int>& order) const {
    color[v] = 1;
    auto it = adjacencyList.find(v);
    if (it != adjacencyList.end())
        for (int n : it->second)
            if (color[n] == 0) dfsTopo(n, color, order);
    color[v] = 2;
    order.push_back(v);   // после обработки всех соседей
}

bool DependencyGraph::topologicalSort(std::vector<int>& result, std::string& error) const {
    error.clear(); result.clear();
    if (hasCycle()) { error = "Graph contains a cycle"; return false; }
    std::unordered_map<int, int> color;
    std::vector<int> order;
    for (int v : sortedVertices())
        if (color[v] == 0) dfsTopo(v, color, order);
    for (size_t i = order.size(); i > 0; --i) result.push_back(order[i - 1]);  // разворот
    return true;
}

std::vector<int> DependencyGraph::getSuccessors(int id) const {
    auto it = adjacencyList.find(id);
    if (it == adjacencyList.end()) return {};
    std::vector<int> r = it->second;
    insertionSortInts(r);
    return r;
}

std::vector<int> DependencyGraph::getPredecessors(int id) const {
    std::vector<int> r;
    for (const auto& kv : adjacencyList)
        for (int n : kv.second) if (n == id) { r.push_back(kv.first); break; }
    insertionSortInts(r);
    return r;
}

bool DependencyGraph::recommendedOrder(const std::vector<Task>& tasks,
                                       std::vector<int>& result, std::string& error) const {
    error.clear(); result.clear();
    if (hasCycle()) { error = "Graph contains a cycle"; return false; }

    std::unordered_map<int, const Task*> byId;
    for (const auto& t : tasks) byId[t.id] = &t;

    // Алгоритм Кана: indegree + выбор "готовой" задачи с лучшим приоритетом
    std::unordered_map<int, int> indeg;
    for (int v : sortedVertices()) indeg[v] += 0;
    for (const auto& kv : adjacencyList) for (int n : kv.second) indeg[n]++;

    std::vector<int> ready;
    for (const auto& kv : indeg) if (kv.second == 0) ready.push_back(kv.first);

    while (!ready.empty()) {
        size_t best = 0;
        for (size_t i = 1; i < ready.size(); ++i) {
            int a = ready[i], b = ready[best];
            int pa = byId.count(a) ? byId[a]->priority : 3;
            int pb = byId.count(b) ? byId[b]->priority : 3;
            if (pa < pb || (pa == pb && a < b)) best = i;
        }
        int v = ready[best];
        ready.erase(ready.begin() + best);
        bool done = byId.count(v) && byId[v]->status;
        if (!done) result.push_back(v);
        for (int n : adjacencyList.at(v))
            if (--indeg[n] == 0) ready.push_back(n);
    }
    return true;
}
