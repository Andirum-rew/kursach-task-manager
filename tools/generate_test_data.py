#!/usr/bin/env python3
"""
Генератор тестовых данных Task Manager-Library (Role V).

Запуск из корня репозитория:
    python tools/generate_test_data.py            # малые наборы + файлы с ошибками
    python tools/generate_test_data.py --large    # + наборы 100..50000 задач (папка tests/data/large)

Все файлы детерминированы (фиксированный seed): повторный запуск даёт тот же результат.
Формат совпадает с ТЗ: id, name, priority, status, deadline (+ tags как расширение).
"""
import argparse
import csv
import json
import random
from datetime import date, timedelta
from pathlib import Path

TODAY = "2026-12-07"          # «сегодня» для ожидаемых результатов (просроченные, срок сегодня)
CSV_HEADER = ["id", "name", "priority", "status", "deadline", "tags"]
SEED = 2026


# ---------------------------------------------------------------- запись файлов

def write_text(path: Path, text: str, bom: bool = False):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        if bom:
            f.write("﻿")
        f.write(text)


def write_csv(path: Path, tasks, eol="\n", bom=False):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        if bom:
            f.write("﻿")
        w = csv.writer(f, lineterminator=eol, quoting=csv.QUOTE_MINIMAL)
        w.writerow(CSV_HEADER)
        for t in tasks:
            w.writerow([t["id"], t["name"], t["priority"],
                        "true" if t["status"] else "false", t["deadline"],
                        json.dumps(t["tags"], ensure_ascii=False)])


def write_json(path: Path, tasks):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        json.dump(tasks, f, ensure_ascii=False, indent=4)


def write_both(folder: Path, stem: str, tasks):
    write_csv(folder / f"{stem}.csv", tasks)
    write_json(folder / f"{stem}.json", tasks)


def T(i, name, pr, st, dl, tags):
    return {"id": i, "name": name, "priority": pr, "status": st, "deadline": dl, "tags": tags}


# ---------------------------------------------------------------- наборы данных

# 10 задач вручную: ожидаемые результаты известны заранее (см. expected_tasks10)
TASKS_10 = [
    T(1, "Прочитать «Дюна»", 2, False, "2026-12-20", ["Книги", "Личное"]),
    T(2, "Посмотреть «Интерстеллар»", 3, True, "2026-11-30", ["Фильмы"]),
    T(3, "Сдать курсовую работу", 1, False, "2026-12-15", ["Учёба", "Программирование"]),
    T(4, "Пройти Hades", 4, False, "2026-12-07", ["Игры", "Личное"]),
    T(5, "Написать тесты для модуля поиска", 1, False, "2026-12-05", ["Учёба", "Программирование"]),
    T(6, "Досмотреть «Шерлок», 3 сезон", 5, False, "2027-01-10", ["Сериалы"]),
    T(7, "Купить подарок к Новому году", 2, False, "2026-12-25", ["Личное"]),
    T(8, "Подготовить отчёт по практике", 3, True, "2026-12-01", ["Учёба"]),
    T(9, "Прочитать «Чистый код»", 2, False, "2026-11-28", ["Книги", "Программирование"]),
    T(10, "Сходить в кино на «Начало»", 4, False, "2027-01-05", ["Фильмы", "Личное"]),
]

TASK_1 = [T(1, "Единственная задача", 3, False, "2026-12-31", ["Личное"])]

# зависимости: «taskId зависит от dependsOn» (как в API_CONTRACT.md)
DEPS_10_VALID = [
    {"taskId": 3, "dependsOn": 5},   # курсовую сдаём после тестов
    {"taskId": 3, "dependsOn": 8},   # и после отчёта
    {"taskId": 5, "dependsOn": 9},   # тесты пишем после «Чистого кода»
]
DEPS_10_INVALID = [
    {"taskId": 9, "dependsOn": 3, "reason": "цикл: 9 -> 3 -> 5 -> 9", "expect": "409 Conflict"},
    {"taskId": 4, "dependsOn": 4, "reason": "зависимость задачи от самой себя", "expect": "400 Bad Request"},
    {"taskId": 3, "dependsOn": 5, "reason": "такая зависимость уже существует", "expect": "409 Conflict"},
    {"taskId": 99, "dependsOn": 1, "reason": "задачи 99 не существует", "expect": "404 Not Found"},
    {"taskId": 1, "dependsOn": 99, "reason": "задачи 99 не существует", "expect": "404 Not Found"},
]

LIBRARY = {
    "Книги": ("Прочитать", ["«Дюна»", "«Мастер и Маргарита»", "«Чистый код»", "«1984»",
                           "«Преступление и наказание»", "«Война и мир»", "«Три товарища»",
                           "«Мартин Иден»", "«Sapiens»", "«Алгоритмы: построение и анализ»"]),
    "Фильмы": ("Посмотреть", ["«Интерстеллар»", "«Начало»", "«Брат»", "«Матрица»",
                             "«Бегущий по лезвию»", "«Зелёная миля»", "«Паразиты»",
                             "«Ирония судьбы»", "«Достучаться до небес»", "«Побег из Шоушенка»"]),
    "Сериалы": ("Досмотреть", ["«Шерлок»", "«Тьма»", "«Во все тяжкие»", "«Рик и Морти»",
                              "«Чернобыль»", "«Игра в кальмара»", "«Острые козырьки»",
                              "«Ведьмак»", "«Сверхъестественное»", "«Офис»"]),
    "Игры": ("Пройти", ["Hades", "Portal 2", "Disco Elysium", "Hollow Knight", "Stardew Valley",
                       "The Witcher 3", "Celeste", "Return of the Obra Dinn", "Outer Wilds",
                       "Hollow Knight: Silksong"]),
}
WORK = ["Подготовить отчёт по лабораторной №{n}", "Написать тесты для модуля {m}",
        "Сдать практику по алгоритмам", "Разобрать задачи по графам",
        "Исправить замечания по курсовой", "Подготовиться к коллоквиуму",
        "Оформить README проекта", "Сделать резервную копию данных",
        "Проверить код на утечки памяти", "Обновить документацию API"]
MODULES = ["поиска", "сортировки", "фильтров", "хранилища", "графа", "статистики"]
WORK_TAGS = ["Учёба", "Работа", "Программирование", "Срочно"]


def generate(n, seed, generic=False):
    """n задач. generic=True — короткие уникальные названия (для больших наборов)."""
    rng = random.Random(seed)
    base = date(2026, 11, 15)
    tasks = []
    for i in range(1, n + 1):
        pr = rng.choices([1, 2, 3, 4, 5], weights=[10, 20, 35, 20, 15])[0]
        st = rng.random() < 0.35
        dl = (base + timedelta(days=rng.randint(0, 105))).isoformat()
        if generic:
            name = f"Задача {i:06d}"
            tags = rng.sample(["Книги", "Фильмы", "Сериалы", "Игры", "Учёба", "Личное"],
                              rng.randint(0, 2))
        elif rng.random() < 0.6:
            cat = rng.choice(list(LIBRARY))
            verb, titles = LIBRARY[cat]
            name = f"{verb} {rng.choice(titles)}"
            tags = [cat]
            if rng.random() < 0.5:
                tags.append(rng.choice(["Личное", "Срочно"]))
        else:
            name = rng.choice(WORK).format(n=rng.randint(1, 8), m=rng.choice(MODULES))
            tags = rng.sample(WORK_TAGS, rng.randint(1, 2))
        tasks.append(T(i, name, pr, st, dl, tags))
    return tasks


TASKS_100 = generate(100, SEED)

TASKS_SPECIAL = [
    T(1, "Купить хлеб, молоко и яйца", 3, False, "2026-12-10", ["Дом"]),
    T(2, 'Прочитать главу "Введение" в «Дюне»', 2, False, "2026-12-11", ["Книги"]),
    T(3, "Подготовить список:\nпункт 1\nпункт 2", 3, False, "2026-12-12", ["Личное"]),
    T(4, "Проверить   пробелы   внутри", 4, False, "2026-12-13", []),
    T(5, "ЗАГЛАВНЫЕ буквы и Строчные", 3, True, "2026-12-14", ["Учёба"]),
    T(6, "Ёлка на Новый год", 2, False, "2026-12-30", ["Дом", "Личное"]),
    T(7, "Купить 🍎 и 🍌", 5, False, "2026-12-15", ["Дом"]),
    T(8, "Task with ASCII only", 1, False, "2026-12-16", ["Programming"]),
    T(9, "Тег с запятой и кавычками", 3, False, "2026-12-17",
      ["Книги, детективы", '"Особый" тег']),
]


# ---------------------------------------------------------------- ожидаемые результаты tasks_10

def expected_tasks10(tasks, today=TODAY):
    exp = {}
    exp["total"] = len(tasks)
    exp["completed"] = sum(t["status"] for t in tasks)
    exp["pending"] = exp["total"] - exp["completed"]
    exp["overdue"] = [t["id"] for t in tasks if not t["status"] and t["deadline"] < today]
    exp["due_today"] = [t["id"] for t in tasks if not t["status"] and t["deadline"] == today]
    exp["percent"] = 100.0 * exp["completed"] / exp["total"]
    exp["distribution"] = [sum(1 for t in tasks if t["priority"] == p) for p in range(1, 6)]
    by_pr = sorted(tasks, key=lambda t: (t["priority"], t["id"]))
    exp["sort_priority"] = [t["id"] for t in by_pr]
    exp["sort_deadline"] = [t["id"] for t in sorted(tasks, key=lambda t: (t["deadline"], t["id"]))]
    exp["sort_name"] = [t["id"] for t in sorted(tasks, key=lambda t: (t["name"].lower(), t["id"]))]
    exp["top3"] = exp["sort_priority"][:3]
    exp["top5"] = exp["sort_priority"][:5]
    exp["tag_books"] = [t["id"] for t in tasks if "Книги" in t["tags"]]
    exp["tag_study_and_prog"] = [t["id"] for t in tasks
                                 if "Учёба" in t["tags"] and "Программирование" in t["tags"]]
    exp["tag_books_or_games"] = [t["id"] for t in tasks
                                 if "Книги" in t["tags"] or "Игры" in t["tags"]]
    exp["combo_pending_p12"] = [t["id"] for t in tasks
                                if not t["status"] and 1 <= t["priority"] <= 2]
    exp["combo_pending_p12_dec"] = [t["id"] for t in tasks
                                    if not t["status"] and 1 <= t["priority"] <= 2
                                    and "2026-12-01" <= t["deadline"] <= "2026-12-31"]
    exp["search_read"] = [t["id"] for t in tasks if "прочитать" in t["name"].lower()]
    return exp


def recommended_order(tasks, deps):
    """Алгоритм Кана: из готовых берём задачу с лучшим приоритетом (затем меньший id);
    выполненные пропускаются. deps: taskId зависит от dependsOn."""
    info = {t["id"]: t for t in tasks}
    succ = {t["id"]: [] for t in tasks}
    indeg = {t["id"]: 0 for t in tasks}
    for d in deps:
        succ[d["dependsOn"]].append(d["taskId"])
        indeg[d["taskId"]] += 1
    ready = [i for i, k in indeg.items() if k == 0]
    out = []
    while ready:
        ready.sort(key=lambda i: (info[i]["priority"], i))
        v = ready.pop(0)
        if not info[v]["status"]:
            out.append(v)
        for n in succ[v]:
            indeg[n] -= 1
            if indeg[n] == 0:
                ready.append(n)
    return out


# ---------------------------------------------------------------- файлы с ошибками

H = ",".join(CSV_HEADER)


def row(i=1, name=None, pr="3", st="false", dl="2026-12-20", tags='"[""Учёба""]"'):
    name = f"Задача {i}" if name is None else name
    return f"{i},{name},{pr},{st},{dl},{tags}"


def ctext(*rows, header=H):
    return header + "\n" + "\n".join(rows) + "\n"


INVALID_CSV = [
    ("empty_file.csv", "", "Пустой файл (0 байт)"),
    ("bad_header_name.csv", ctext(row(1), header="id,title,priority,status,deadline,tags"),
     "В заголовке «title» вместо «name»"),
    ("bad_header_columns.csv", "id,name,priority\n1,A,3\n", "Заголовок с тремя столбцами"),
    ("priority_zero.csv", ctext(row(1, pr="0")), "Приоритет 0 (допустимо 1–5)"),
    ("priority_six.csv", ctext(row(1, pr="6")), "Приоритет 6 (допустимо 1–5)"),
    ("priority_text.csv", ctext(row(1, pr="высокий")), "Приоритет — не число"),
    ("priority_decimal.csv", ctext(row(1, pr="2.5")), "Приоритет — дробное число"),
    ("date_wrong_format.csv", ctext(row(1, dl="14-12-2026")), "Дата в формате DD-MM-YYYY"),
    ("date_nonexistent.csv", ctext(row(1, dl="2026-02-30")), "Несуществующая дата 30 февраля"),
    ("date_month_13.csv", ctext(row(1, dl="2026-13-10")), "Месяц 13"),
    ("date_empty.csv", ctext(row(1, dl="")), "Пустой срок (срок обязателен)"),
    ("name_empty.csv", ctext(row(1, name="")), "Пустое название"),
    ("name_spaces.csv", ctext(row(1, name="    ")), "Название из одних пробелов"),
    ("status_word.csv", ctext(row(1, st="done")), "Статус «done» вместо true/false"),
    ("status_number.csv", ctext(row(1, st="1")), "Статус «1» вместо true/false"),
    ("duplicate_id.csv", ctext(row(1), row(2), row(1)), "Повторяющийся ID"),
    ("id_zero.csv", ctext(row(0)), "ID равен 0"),
    ("id_negative.csv", ctext(row(-5)), "Отрицательный ID"),
    ("id_text.csv", ctext(row("abc")), "ID — не число"),
    ("id_too_large.csv", ctext(row(99999999999)), "ID не помещается в int"),
    ("missing_field.csv", "id,name,priority,status,deadline,tags\n1,Задача,3,false\n",
     "В строке 4 поля вместо 5–6"),
    ("extra_field.csv", ctext(row(1) + ",лишнее"), "В строке 7 полей"),
    ("unclosed_quote.csv", H + '\n1,"Задача,3,false,2026-12-20,[]\n', "Незакрытая кавычка"),
    ("text_after_quote.csv", H + '\n1,"Задача"x,3,false,2026-12-20,[]\n',
     "Текст после закрывающей кавычки"),
    ("quote_inside_unquoted.csv", H + '\n1,Задача "A",3,false,2026-12-20,[]\n',
     "Кавычка внутри поля без кавычек"),
    ("tags_not_json.csv", ctext(row(1, tags="Книги")), "Столбец tags не JSON"),
    ("tags_not_array.csv", ctext(row(1, tags='"{""a"": 1}"')), "tags — объект, а не массив"),
    ("tags_item_not_string.csv", ctext(row(1, tags='"[1,2]"')), "В tags числа вместо строк"),
    ("tags_empty_tag.csv", ctext(row(1, tags='"[""Книги"",""   ""]"')), "Пустой тег (пробелы)"),
    ("tags_duplicate.csv", ctext(row(1, tags='"[""Книги"",""Книги""]"')), "Повторяющийся тег"),
    ("tags_duplicate_case.csv", ctext(row(1, tags='"[""Книги"",""книги""]"')),
     "Теги «Книги» и «книги» (различаются только регистром)"),
    ("one_bad_row_among_valid.csv",
     ctext(row(1), row(2), row(3), row(4), row(5), row(6, pr="9")),
     "5 корректных строк и одна с приоритетом 9: импорт атомарный, не должно загрузиться ничего"),
]

BASE = {"id": 1, "name": "Задача", "priority": 3, "status": False,
        "deadline": "2026-12-20", "tags": ["Учёба"]}


def mod(**kw):
    return dict(BASE, **kw)


def drop(key):
    return {k: v for k, v in BASE.items() if k != key}


def jtext(items):
    return json.dumps(items, ensure_ascii=False, indent=2)


INVALID_JSON = [
    ("empty_file.json", "", "Пустой файл (0 байт)"),
    ("malformed.json", "{ invalid json }", "Синтаксическая ошибка JSON"),
    ("truncated.json", '[{"id": 1, "name": "Задача"', "Обрезанный файл"),
    ("root_object.json", '{"id": 1}', "Корень — объект, а не массив"),
    ("item_not_object.json", "[1, 2]", "Элементы массива — не объекты"),
    ("missing_name.json", jtext([drop("name")]), "Нет поля name"),
    ("missing_deadline.json", jtext([drop("deadline")]), "Нет поля deadline (срок обязателен)"),
    ("missing_id.json", jtext([drop("id")]), "Нет поля id"),
    ("id_string.json", jtext([mod(id="1")]), "id — строка"),
    ("id_float.json", jtext([mod(id=1.5)]), "id — дробное число"),
    ("id_too_large.json", jtext([mod(id=99999999999)]), "id не помещается в int"),
    ("priority_string.json", jtext([mod(priority="2")]), "priority — строка"),
    ("priority_zero.json", jtext([mod(priority=0)]), "Приоритет 0"),
    ("priority_six.json", jtext([mod(priority=6)]), "Приоритет 6"),
    ("priority_overflow.json", jtext([mod(priority=4294967297)]),
     "Приоритет не помещается в int (после усечения был бы 1)"),
    ("status_string.json", jtext([mod(status="true")]), "status — строка"),
    ("status_number.json", jtext([mod(status=1)]), "status — число"),
    ("deadline_number.json", jtext([mod(deadline=20261214)]), "deadline — число"),
    ("date_nonexistent.json", jtext([mod(deadline="2026-02-30")]), "Несуществующая дата"),
    ("date_wrong_format.json", jtext([mod(deadline="14.12.2026")]), "Дата в формате DD.MM.YYYY"),
    ("name_empty.json", jtext([mod(name="")]), "Пустое название"),
    ("duplicate_id.json", jtext([mod(id=1), mod(id=1, name="Другая")]), "Повторяющийся ID"),
    ("tags_not_array.json", jtext([mod(tags="Книги")]), "tags — строка, а не массив"),
    ("tag_not_string.json", jtext([mod(tags=[1])]), "Тег — число"),
    ("tag_empty.json", jtext([mod(tags=["Книги", "  "])]), "Пустой тег"),
    ("tags_duplicate.json", jtext([mod(tags=["Книги", "Книги"])]), "Повторяющийся тег"),
    ("tags_duplicate_case.json", jtext([mod(tags=["Книги", "книги"])]),
     "Теги, различающиеся только регистром"),
    ("one_bad_among_valid.json",
     jtext([mod(id=i, name=f"Задача {i}") for i in range(1, 6)] + [mod(id=6, priority=9)]),
     "5 корректных задач и одна с приоритетом 9: ничего не должно загрузиться"),
]


# ---------------------------------------------------------------- README данных

def ids(lst):
    return ", ".join(str(x) for x in lst)


def make_readme(exp, rec):
    d = exp["distribution"]
    lines = []
    a = lines.append
    a("# Тестовые данные (Role V)")
    a("")
    a("Файлы создаёт `tools/generate_test_data.py` (фиксированный seed, результат одинаков при каждом запуске).")
    a(f"Для ожидаемых результатов «сегодня» = **{TODAY}**.")
    a("")
    a("Формат записи: `id, name, priority (1–5, 1 — высший), status (true/false), deadline (YYYY-MM-DD, обязателен), tags`.")
    a("Столбец `tags` в CSV — JSON-массив строк; старый формат без `tags` (5 столбцов) тоже поддерживается.")
    a("")
    a("## Корректные файлы (`valid/`)")
    a("")
    a("| Файл | Содержимое | Ожидаемый результат загрузки |")
    a("|---|---|---|")
    a("| `tasks_0.csv`, `tasks_0.json` | пустой список (только заголовок / `[]`) | 0 задач; в интерфейсе — только кнопки «Добавить» и «Загрузить» |")
    a("| `tasks_1.csv`, `tasks_1.json` | одна задача | 1 задача |")
    a("| `tasks_10.csv`, `tasks_10.json` | 10 задач вручную: библиотека и учёба, есть просроченные, выполненные и со сроком «сегодня» | 10 задач, результаты ниже |")
    a("| `tasks_100.csv`, `tasks_100.json` | 100 задач (книги, фильмы, сериалы, игры, учёба), все приоритеты, оба статуса | 100 задач, ID 1–100 |")
    a("| `tasks_special.csv`, `tasks_special.json` | запятые, кавычки, перенос строки в названии, эмодзи, кириллица, теги с запятой | 9 задач, названия не искажаются |")
    a("| `tasks_legacy_5cols.csv` | старый формат без столбца `tags` | 5 задач с пустыми тегами |")
    a("| `tasks_utf8_bom.csv` | CSV с меткой BOM в начале | 3 задачи |")
    a("| `tasks_crlf.csv` | CSV с переносами Windows (CRLF), последнее поле в кавычках | 4 задачи |")
    a("")
    a("Наборы 100, 500, 1000, 5000, 10000, 50000 для анализа из ТЗ создаёт `--large` (папка `large/`, в Git не добавляется).")
    a("")
    a("### Ожидаемые результаты для `tasks_10`")
    a("")
    a("| Проверка | Ожидание |")
    a("|---|---|")
    a(f"| Статистика | всего {exp['total']}, выполнено {exp['completed']}, не выполнено {exp['pending']}, выполнено {exp['percent']:.0f}% |")
    a(f"| Распределение по приоритетам 1…5 | {', '.join(str(x) for x in d)} |")
    a(f"| Просроченные (срок раньше {TODAY}, не выполнены) | ID {ids(exp['overdue'])} |")
    a(f"| Срок сегодня | ID {ids(exp['due_today'])} |")
    a(f"| Top-3 по приоритету | ID {ids(exp['top3'])} |")
    a(f"| Top-5 по приоритету | ID {ids(exp['top5'])} |")
    a(f"| Сортировка по приоритету (при равенстве по ID) | {ids(exp['sort_priority'])} |")
    a(f"| Сортировка по сроку | {ids(exp['sort_deadline'])} |")
    a(f"| Сортировка по названию (без учёта регистра) | {ids(exp['sort_name'])} |")
    a(f"| Поиск «прочитать» (любой регистр) | ID {ids(exp['search_read'])} |")
    a(f"| Фильтр: тег «Книги» | ID {ids(exp['tag_books'])} |")
    a(f"| Фильтр: теги «Учёба» И «Программирование» | ID {ids(exp['tag_study_and_prog'])} |")
    a(f"| Фильтр: теги «Книги» ИЛИ «Игры» | ID {ids(exp['tag_books_or_games'])} |")
    a(f"| Фильтр: не выполнено + приоритет 1–2 | ID {ids(exp['combo_pending_p12'])} |")
    a(f"| Фильтр: не выполнено + приоритет 1–2 + срок 01–31 декабря 2026 | ID {ids(exp['combo_pending_p12_dec'])} |")
    a(f"| Рекомендованный порядок с зависимостями из `deps_tasks10_valid.json` | {ids(rec)} |")
    a("")
    a("## Зависимости (`dependencies/`)")
    a("")
    a("Формат как в `API_CONTRACT.md`: `taskId` зависит от `dependsOn`, то есть `dependsOn` выполняется раньше.")
    a("")
    a("- `deps_tasks10_valid.json` — три корректные зависимости для `tasks_10` (цепочка 9 → 5 → 3 и 8 → 3). Добавляются все без ошибок.")
    a("- `deps_tasks10_invalid.json` — зависимости, которые нужно отклонить **после** добавления корректных (поле `reason` — причина, `expect` — ожидаемый ответ).")
    a("")
    a("## Файлы с ошибками (`invalid/`)")
    a("")
    a("Каждый файл должен быть **отклонён целиком** с понятным сообщением; уже загруженные задачи не меняются (атомарность).")
    a("")
    a("### CSV (`invalid/csv/`)")
    a("")
    a("| Файл | Что не так |")
    a("|---|---|")
    for name, _, why in INVALID_CSV:
        a(f"| `{name}` | {why} |")
    a("")
    a("### JSON (`invalid/json/`)")
    a("")
    a("| Файл | Что не так |")
    a("|---|---|")
    for name, _, why in INVALID_JSON:
        a(f"| `{name}` | {why} |")
    a("")
    a("## Ручные сценарии для интерфейса")
    a("")
    a("| Сценарий | Действия | Ожидание |")
    a("|---|---|---|")
    a("| Пустой список | загрузить `tasks_0.json` или зайти новым пользователем | нет поиска, фильтров и сортировки, только «Добавить задачу» и «Загрузить» |")
    a("| 10 задач | загрузить `tasks_10.csv` | совпадает с таблицей ожиданий выше |")
    a("| 100 задач | загрузить `tasks_100.json` | список открывается без задержек, сортировка и фильтры работают |")
    a("| Ошибка импорта | загрузить любой файл из `invalid/` | сообщение об ошибке, список не изменился |")
    a("| Медленная сеть | в DevTools → Network выбрать «Slow 3G», выполнить поиск | виден индикатор загрузки, интерфейс не зависает, результат приходит |")
    a("| Прерывание поиска | ввести запрос и сразу изменить его или очистить поле | отображается результат последнего запроса, предыдущий отменяется |")
    a("")
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="tests/data", help="папка для данных")
    ap.add_argument("--large", action="store_true", help="создать наборы 500…50000 задач")
    args = ap.parse_args()
    out = Path(args.out)

    valid = out / "valid"
    write_both(valid, "tasks_0", [])
    write_both(valid, "tasks_1", TASK_1)
    write_both(valid, "tasks_10", TASKS_10)
    write_both(valid, "tasks_100", TASKS_100)
    write_both(valid, "tasks_special", TASKS_SPECIAL)

    # старый формат: 5 строк без запятых в названии, столбца tags нет
    legacy_tasks = [t for t in TASKS_10 if "," not in t["name"]][:5]
    legacy = ["id,name,priority,status,deadline"] + [
        f"{t['id']},{t['name']},{t['priority']},{'true' if t['status'] else 'false'},{t['deadline']}"
        for t in legacy_tasks]
    write_text(valid / "tasks_legacy_5cols.csv", "\n".join(legacy) + "\n")

    write_csv(valid / "tasks_utf8_bom.csv", TASKS_10[:3], bom=True)
    write_csv(valid / "tasks_crlf.csv", TASKS_10[:4], eol="\r\n")

    dep = out / "dependencies"
    write_text(dep / "deps_tasks10_valid.json", jtext(DEPS_10_VALID) + "\n")
    write_text(dep / "deps_tasks10_invalid.json", jtext(DEPS_10_INVALID) + "\n")

    for name, content, _ in INVALID_CSV:
        write_text(out / "invalid" / "csv" / name, content)
    for name, content, _ in INVALID_JSON:
        write_text(out / "invalid" / "json" / name, content)

    exp = expected_tasks10(TASKS_10)
    rec = recommended_order(TASKS_10, DEPS_10_VALID)
    write_text(out / "README.md", make_readme(exp, rec))

    if args.large:
        for n in (500, 1000, 5000, 10000, 50000):
            write_both(out / "large", f"tasks_{n}", generate(n, SEED + n, generic=True))

    print("Готово:", out.resolve())
    print("tasks_10 ожидания:", json.dumps(exp, ensure_ascii=False))
    print("рекомендованный порядок:", rec)


if __name__ == "__main__":
    main()
