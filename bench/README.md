# Бенчмарк Role A

Расширенные замеры поиска, сортировок и получения Top-N. Все алгоритмы —
собственные реализации проекта, без стандартных `std::sort` и `std::lower_bound`.

## Что измеряется

| Группа | Алгоритмы | Сценарии |
|---|---|---|
| Поиск | линейный, бинарный | элемент в начале, в середине, в конце, отсутствующий |
| Сортировка | быстрая, вставками, слиянием | случайные, отсортированные и обратные данные; поля `priority`, `name`, `deadline` |
| Top-N | полная сортировка, BST | N = 1, 10, 100, 1000; построение и повторный запрос |

Размеры наборов: 100, 500, 1000, 5000, 10000, 50000 задач.

## Запуск

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target benchmark -j
cd build && ./benchmark        # файл bench/results/benchmark_results.csv
```

Замеры обязательно выполнять в Release: в Debug числа не отражают реальную
сложность алгоритмов. Полный прогон занимает около 7 минут на двух ядрах
(основное время — сортировка вставками на 50 000 задач).

Графики:

```bash
pip install pandas matplotlib
python3 bench/plot_results.py   # PNG в docs/charts/
```

## Формат результата

`bench/results/benchmark_results.csv`:

```csv
Category,Algorithm,Field,Pattern,Size,N,Repetitions,AverageTime_us
Search,Linear,name,first,100,100,1000,5.4143
```

- `Category` — `Search`, `Sorting`, `TopN_FullSort`, `TopN_BST_build`,
  `TopN_BST_query`, `TopN_sort_query`;
- `Field` — поле сортировки или `name` для поиска;
- `Pattern` — сценарий входных данных;
- `Size` — количество задач в наборе;
- `N` — сколько задач выбирается (только для Top-N);
- `Repetitions` — число повторов, по которым усреднено время;
- `AverageTime_us` — среднее время одной операции в микросекундах.

## Файлы BST

`bench/bst_reference/` — копия `bst.h` и `bst.cpp` из ветки Role B
(`feature/role-b-algorithms`, коммит `3d801fa`). Нужна, чтобы бенчмарк
собирался независимо от ветки Role B и не ломался при её изменениях.
Вариант `BST patched` реализован внутри `benchmark.cpp`: то же дерево, но
проверка дубликата `id` идёт через `unordered_set` за O(1) вместо обхода
всего дерева.
