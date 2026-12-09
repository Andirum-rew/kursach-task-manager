#include "workspace.h"
#include "storage.h"
#include "users.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>

using json = nlohmann::json;

UserWorkspace::UserWorkspace(const std::string& dataDir, int userId)
    : tasksPath_(userTasksPath(dataDir, userId)) {
    std::filesystem::path p(tasksPath_);
    depsPath_ = (p.parent_path() / "dependencies.json").string();
}

Task* UserWorkspace::findTask(int id) {
    for (Task& t : tasks) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

void UserWorkspace::resetGraph() {
    graph = DependencyGraph();
    for (const Task& t : tasks) graph.addTask(t.id);
}

bool UserWorkspace::load(std::string& error) {
    tasks.clear();
    resetGraph();

    if (std::filesystem::exists(tasksPath_)) {
        if (!loadTasksFromJSON(tasksPath_, tasks, error)) return false;
    }
    resetGraph();

    if (std::filesystem::exists(depsPath_)) {
        std::ifstream in(depsPath_, std::ios::binary);
        std::stringstream buffer;
        buffer << in.rdbuf();
        json data = json::parse(buffer.str(), nullptr, false);
        if (data.is_discarded() || !data.contains("dependencies") || !data["dependencies"].is_array()) {
            error = "Файл зависимостей повреждён.";
            return false;
        }
        for (const auto& item : data["dependencies"]) {
            if (!item.is_object() || !item.contains("taskId") || !item.contains("dependsOn") ||
                !item["taskId"].is_number_integer() || !item["dependsOn"].is_number_integer()) {
                continue;
            }
            std::string ignored;
            // Ребро идёт от предпосылки к зависимой задаче.
            graph.addDependency(item["dependsOn"].get<int>(), item["taskId"].get<int>(), ignored);
        }
    }
    error.clear();
    return true;
}

bool UserWorkspace::saveTasks(std::string& error) const {
    return saveTasksToJSON(tasks, tasksPath_, error);
}

bool UserWorkspace::saveDependencies(std::string& error) const {
    json list = json::array();
    for (const Task& t : tasks) {
        // successors(t) — задачи, которые зависят от t
        for (int dependent : graph.getSuccessors(t.id)) {
            list.push_back({{"taskId", dependent}, {"dependsOn", t.id}});
        }
    }
    json data = {{"dependencies", list}};

    const std::string tmp = depsPath_ + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "Не удалось записать файл зависимостей.";
            return false;
        }
        out << data.dump(2);
        if (!out) {
            error = "Не удалось записать файл зависимостей.";
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, depsPath_, ec);
    if (ec) {
        error = "Не удалось сохранить файл зависимостей.";
        return false;
    }
    error.clear();
    return true;
}
