
#include "storage.h"

#include <iostream>
#include <vector>
#include <string>

int main() {
    std::vector<Task> tasks;
    std::string error;

    std::cout << "=== STORAGE MODULE TEST ===\n\n";

    // 1. Проверяем добавление задачи
    Task task1;
    task1.id = 1;
    task1.name = "Learn C++";
    task1.priority = 2;
    task1.status = false;
    task1.deadline = "2026-11-10";

    if (addTask(tasks, task1, error)) {
        std::cout << "[OK] Task added\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    // 2. Проверяем добавление задачи с повторяющимся ID
    if (!addTask(tasks, task1, error)) {
        std::cout << "[OK] Duplicate ID rejected\n";
    }
    else {
        std::cout << "[ERROR] Duplicate ID was accepted\n";
        return 1;
    }

    // 3. Проверяем валидацию даты
    Task invalidTask;
    invalidTask.id = 2;
    invalidTask.name = "Invalid date test";
    invalidTask.priority = 3;
    invalidTask.status = false;
    invalidTask.deadline = "2026-02-29";

    if (!validateTask(invalidTask, error)) {
        std::cout << "[OK] Invalid date rejected\n";
    }
    else {
        std::cout << "[ERROR] Invalid date was accepted\n";
        return 1;
    }

    // 4. Проверяем изменение задачи
    Task updatedTask = task1;
    updatedTask.name = "Learn advanced C++";
    updatedTask.priority = 1;

    if (updateTask(tasks, 1, updatedTask, error)) {
        std::cout << "[OK] Task updated\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    // 5. Проверяем сохранение в CSV
    if (saveTasksToCSV(tasks, "tasks_test.csv", error)) {
        std::cout << "[OK] CSV saved\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    // 6. Проверяем загрузку из CSV
    std::vector<Task> csvTasks;

    if (loadTasksFromCSV("tasks_test.csv", csvTasks, error)) {
        std::cout << "[OK] CSV loaded\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    // 7. Проверяем сохранение в JSON
    if (saveTasksToJSON(tasks, "tasks_test.json", error)) {
        std::cout << "[OK] JSON saved\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    // 8. Проверяем загрузку из JSON
    std::vector<Task> jsonTasks;

    if (loadTasksFromJSON("tasks_test.json", jsonTasks, error)) {
        std::cout << "[OK] JSON loaded\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    // 9. Проверяем удаление задачи
    if (deleteTask(tasks, 1, error)) {
        std::cout << "[OK] Task deleted\n";
    }
    else {
        std::cout << "[ERROR] " << error << '\n';
        return 1;
    }

    std::cout << "\nAll tests passed!\n";

    return 0;
}
