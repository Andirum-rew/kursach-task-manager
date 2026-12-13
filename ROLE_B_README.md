# Role B: граф зависимостей, BST, статистика

Модули: `include/dependency_graph.h`, `include/bst.h`, `include/statistics.h`.
Тесты: `tests/dependency_graph_test.cpp`, `tests/bst_test.cpp`, `tests/statistics_test.cpp`.

## Как модули связаны с API_CONTRACT.md

| Маршрут | Что вызывать |
|---|---|
| `POST /api/dependencies` `{taskId, dependsOn}` | `graph.addDependency(dependsOn, taskId, err)` — ребро идёт ОТ предпосылки К зависимой задаче. Ошибка (цикл, петля, дубликат, нет задачи) -> 409/400 |
| `DELETE /api/dependencies?taskId&dependsOn` | `graph.removeDependency(dependsOn, taskId, err)` |
| `GET /api/dependencies` | `graph.getSuccessors(id)` для каждой задачи |
| `GET /api/tasks/recommendations` | `graph.recommendedOrder(tasks, order, err)` — только невыполненные, с учётом приоритета |
| `DELETE /api/tasks/{id}` | сначала `graph.hasDependencies(id)`: если true -> 409; иначе удалить из Storage, `graph.removeTask(id)`, `bst.remove(id)` |
| `GET /api/tasks/top?n=&method=bst` | `TaskBST bst(TaskBST::KeyMode::ByPriority); bst.rebuild(tasks); bst.getTopNByPriority(n)` |
| `GET /api/tasks/top?n=&method=sort` | полная сортировка Role A по приоритету, первые N |
| `GET /api/tasks/statistics` | `calculateStatistics(tasks, today)` |

Поля статистики для JSON: `total`=totalTasks, `completed`=completedTasks, `uncompleted`=pendingTasks,
`priorityDistribution["1".."5"]`=priorityDistribution[0..4]. Поля `overdueTasks` и `completionPercentage` — дополнительные.

## Правила
- Граф хранит только ID. Любая правка/удаление задачи -> обновить граф и перестроить BST (`rebuild`).
- Приоритет 1 — самый высокий.
- BST без балансировки: худший случай O(n), средний O(log n).

## Сервер (src/server.cpp, src/workspace.cpp)
- `UserWorkspace` (`include/workspace.h`) хранит задачи и граф зависимостей одного пользователя и сохраняет их в `<data>/users/<id>/`.
- `server.cpp` регистрирует все маршруты из `docs/openapi.yaml`; перед каждым маршрутом, кроме регистрации, входа и выхода, проверяется cookie `session` (иначе 401).
- `TaskBST` хранит индекс id -> задача, поэтому проверка дубликата и поиск по id работают за O(1), а `rebuild` стоит O(n log n) в среднем вместо O(n^2).

