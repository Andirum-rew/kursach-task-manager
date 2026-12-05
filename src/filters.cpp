/*
#include "filters.h"

// Фильтрация по статусу
std::vector<Task> filterByStatus(
    const std::vector<Task>& tasks,
    bool status
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (task.status == status) {
            result.push_back(task);
        }
    }

    return result;
}


// Фильтрация по диапазону приоритетов
std::vector<Task> filterByPriority(
    const std::vector<Task>& tasks,
    int minPriority,
    int maxPriority
) {
    std::vector<Task> result;

    if (minPriority < 1 || maxPriority > 5 ||
        minPriority > maxPriority) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.priority >= minPriority &&
            task.priority <= maxPriority) {
            result.push_back(task);
        }
    }

    return result;
}


// Фильтрация по диапазону дат
std::vector<Task> filterByDeadlineRange(
    const std::vector<Task>& tasks,
    const std::string& from,
    const std::string& to
) {
    std::vector<Task> result;

    if (from > to) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.deadline >= from &&
            task.deadline <= to) {
            result.push_back(task);
        }
    }

    return result;
}


// Поиск просроченных невыполненных задач
std::vector<Task> filterOverdue(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline < today) {
            result.push_back(task);
        }
    }

    return result;
}


// Поиск невыполненных задач со сроком сегодня
std::vector<Task> filterDueToday(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline == today) {
            result.push_back(task);
        }
    }

    return result;
}


// Комбинированная фильтрация
std::vector<Task> filterTasks(
    const std::vector<Task>& tasks,
    const TaskFilters& filters
) {
    std::vector<Task> result;

    // Проверяем корректность критериев
    if (filters.usePriority &&
        (filters.minPriority < 1 ||
         filters.maxPriority > 5 ||
         filters.minPriority > filters.maxPriority)) {
        return result;
    }

    if (filters.useDeadlineRange &&
        filters.deadlineFrom > filters.deadlineTo) {
        return result;
    }

    for (const Task& task : tasks) {

        // Проверка статуса
        if (filters.useStatus &&
            task.status != filters.status) {
            continue;
        }

        // Проверка приоритета
        if (filters.usePriority &&
            (task.priority < filters.minPriority ||
             task.priority > filters.maxPriority)) {
            continue;
        }

        // Проверка срока
        if (filters.useDeadlineRange &&
            (task.deadline < filters.deadlineFrom ||
             task.deadline > filters.deadlineTo)) {
            continue;
        }

        result.push_back(task);
    }

    return result;
}
*/

/*
#include "filters.h"

#include <algorithm>
#include <cctype>

// --------------------------------------------------
// Вспомогательные функции
// --------------------------------------------------

// Удаляет пробелы в начале и конце строки
std::string trimTag(const std::string& str) {
    const std::string whitespace = " \t\r\n";

    size_t first = str.find_first_not_of(whitespace);

    if (first == std::string::npos) {
        return "";
    }

    size_t last = str.find_last_not_of(whitespace);

    return str.substr(first, last - first + 1);
}

// Проверяет наличие конкретного тега у задачи
bool hasTag(const Task& task, const std::string& searchedTag) {
    std::string normalizedSearch = trimTag(searchedTag);

    for (const std::string& tag : task.tags) {
        if (trimTag(tag) == normalizedSearch) {
            return true;
        }
    }

    return false;
}

// Проверяет корректность списка выбранных тегов
bool validateSelectedTags(const std::vector<std::string>& tags) {
    if (tags.empty()) {
        return false;
    }

    for (const std::string& tag : tags) {
        if (trimTag(tag).empty()) {
            return false;
        }
    }

    return true;
}

// --------------------------------------------------
// Фильтрация по статусу
// --------------------------------------------------

std::vector<Task> filterByStatus(
    const std::vector<Task>& tasks,
    bool status
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (task.status == status) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Фильтрация по диапазону приоритетов
// --------------------------------------------------

std::vector<Task> filterByPriority(
    const std::vector<Task>& tasks,
    int minPriority,
    int maxPriority
) {
    std::vector<Task> result;

    if (minPriority < 1 || maxPriority > 5 ||
        minPriority > maxPriority) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.priority >= minPriority &&
            task.priority <= maxPriority) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Фильтрация по диапазону дат
// --------------------------------------------------

std::vector<Task> filterByDeadlineRange(
    const std::vector<Task>& tasks,
    const std::string& from,
    const std::string& to
) {
    std::vector<Task> result;

    if (from > to) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.deadline >= from &&
            task.deadline <= to) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Поиск просроченных невыполненных задач
// --------------------------------------------------

std::vector<Task> filterOverdue(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline < today) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Поиск невыполненных задач со сроком сегодня
// --------------------------------------------------

std::vector<Task> filterDueToday(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline == today) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Фильтрация по тегам
// --------------------------------------------------

std::vector<Task> filterByTags(
    const std::vector<Task>& tasks,
    const std::vector<std::string>& tags,
    bool matchAll
) {
    std::vector<Task> result;

    // Проверяем выбранные теги
    if (!validateSelectedTags(tags)) {
        return result;
    }

    for (const Task& task : tasks) {

        bool matches = matchAll;

        // Проверяем каждый выбранный тег
        for (const std::string& tag : tags) {

            bool found = hasTag(task, tag);

            if (matchAll && !found) {
                // Режим И: отсутствие хотя бы одного тега
                // означает, что задача не подходит
                matches = false;
                break;
            }

            if (!matchAll && found) {
                // Режим ИЛИ: достаточно одного совпадения
                matches = true;
                break;
            }
        }

        if (matches) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Комбинированная фильтрация
// --------------------------------------------------

std::vector<Task> filterTasks(
    const std::vector<Task>& tasks,
    const TaskFilters& filters
) {
    std::vector<Task> result;

    // Проверяем корректность критериев приоритета
    if (filters.usePriority &&
        (filters.minPriority < 1 ||
         filters.maxPriority > 5 ||
         filters.minPriority > filters.maxPriority)) {
        return result;
    }

    // Проверяем корректность диапазона дат
    if (filters.useDeadlineRange &&
        filters.deadlineFrom > filters.deadlineTo) {
        return result;
    }

    // Проверяем выбранные теги
    if (filters.useTags &&
        !validateSelectedTags(filters.tags)) {
        return result;
    }

    for (const Task& task : tasks) {

        // Проверка статуса
        if (filters.useStatus &&
            task.status != filters.status) {
            continue;
        }

        // Проверка приоритета
        if (filters.usePriority &&
            (task.priority < filters.minPriority ||
             task.priority > filters.maxPriority)) {
            continue;
        }

        // Проверка срока
        if (filters.useDeadlineRange &&
            (task.deadline < filters.deadlineFrom ||
             task.deadline > filters.deadlineTo)) {
            continue;
        }

        // Проверка тегов
        if (filters.useTags) {

            bool matches = filters.matchAllTags;

            for (const std::string& tag : filters.tags) {

                bool found = hasTag(task, tag);

                if (filters.matchAllTags && !found) {
                    matches = false;
                    break;
                }

                if (!filters.matchAllTags && found) {
                    matches = true;
                    break;
                }
            }

            if (!matches) {
                continue;
            }
        }

        // Если задача прошла все проверки,
        // добавляем её в результат
        result.push_back(task);
    }

    return result;
}

*/


#include "filters.h"

#include "text_utils.h"

// --------------------------------------------------
// Вспомогательные функции
// --------------------------------------------------

// Проверяет наличие конкретного тега у задачи
// Сравнение без учёта регистра (латиница и кириллица): «Книги» == «книги».
static bool hasTag(const Task& task, const std::string& searchedTag) {
    std::string normalizedSearch = trim(searchedTag);

    for (const std::string& tag : task.tags) {
        if (equalsNoCase(trim(tag), normalizedSearch)) {
            return true;
        }
    }

    return false;
}

// Проверяет корректность списка выбранных тегов
static bool validateSelectedTags(const std::vector<std::string>& tags) {
    if (tags.empty()) {
        return false;
    }

    for (const std::string& tag : tags) {
        if (trim(tag).empty()) {
            return false;
        }
    }

    return true;
}

// --------------------------------------------------
// Фильтрация по статусу
// --------------------------------------------------

std::vector<Task> filterByStatus(
    const std::vector<Task>& tasks,
    bool status
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (task.status == status) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Фильтрация по диапазону приоритетов
// --------------------------------------------------

std::vector<Task> filterByPriority(
    const std::vector<Task>& tasks,
    int minPriority,
    int maxPriority
) {
    std::vector<Task> result;

    if (minPriority < 1 || maxPriority > 5 ||
        minPriority > maxPriority) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.priority >= minPriority &&
            task.priority <= maxPriority) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Фильтрация по диапазону дат
// --------------------------------------------------

std::vector<Task> filterByDeadlineRange(
    const std::vector<Task>& tasks,
    const std::string& from,
    const std::string& to
) {
    std::vector<Task> result;

    if (from > to) {
        return result;
    }

    for (const Task& task : tasks) {
        if (task.deadline >= from &&
            task.deadline <= to) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Поиск просроченных невыполненных задач
// --------------------------------------------------

std::vector<Task> filterOverdue(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline < today) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Поиск невыполненных задач со сроком сегодня
// --------------------------------------------------

std::vector<Task> filterDueToday(
    const std::vector<Task>& tasks,
    const std::string& today
) {
    std::vector<Task> result;

    for (const Task& task : tasks) {
        if (!task.status && task.deadline == today) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Фильтрация по тегам
// --------------------------------------------------

std::vector<Task> filterByTags(
    const std::vector<Task>& tasks,
    const std::vector<std::string>& tags,
    bool matchAll
) {
    std::vector<Task> result;

    // Проверяем выбранные теги
    if (!validateSelectedTags(tags)) {
        return result;
    }

    for (const Task& task : tasks) {

        bool matches = matchAll;

        // Проверяем каждый выбранный тег
        for (const std::string& tag : tags) {

            bool found = hasTag(task, tag);

            if (matchAll && !found) {
                // Режим И: отсутствие хотя бы одного тега
                // означает, что задача не подходит
                matches = false;
                break;
            }

            if (!matchAll && found) {
                // Режим ИЛИ: достаточно одного совпадения
                matches = true;
                break;
            }
        }

        if (matches) {
            result.push_back(task);
        }
    }

    return result;
}

// --------------------------------------------------
// Комбинированная фильтрация
// --------------------------------------------------

std::vector<Task> filterTasks(
    const std::vector<Task>& tasks,
    const TaskFilters& filters
) {
    std::vector<Task> result;

    // Проверяем корректность критериев приоритета
    if (filters.usePriority &&
        (filters.minPriority < 1 ||
         filters.maxPriority > 5 ||
         filters.minPriority > filters.maxPriority)) {
        return result;
    }

    // Проверяем корректность диапазона дат
    if (filters.useDeadlineRange &&
        filters.deadlineFrom > filters.deadlineTo) {
        return result;
    }

    // Проверяем выбранные теги
    if (filters.useTags &&
        !validateSelectedTags(filters.tags)) {
        return result;
    }

    for (const Task& task : tasks) {

        // Проверка статуса
        if (filters.useStatus &&
            task.status != filters.status) {
            continue;
        }

        // Проверка приоритета
        if (filters.usePriority &&
            (task.priority < filters.minPriority ||
             task.priority > filters.maxPriority)) {
            continue;
        }

        // Проверка срока
        if (filters.useDeadlineRange &&
            (task.deadline < filters.deadlineFrom ||
             task.deadline > filters.deadlineTo)) {
            continue;
        }

        // Проверка тегов
        if (filters.useTags) {

            bool matches = filters.matchAllTags;

            for (const std::string& tag : filters.tags) {

                bool found = hasTag(task, tag);

                if (filters.matchAllTags && !found) {
                    matches = false;
                    break;
                }

                if (!filters.matchAllTags && found) {
                    matches = true;
                    break;
                }
            }

            if (!matches) {
                continue;
            }
        }

        // Если задача прошла все проверки,
        // добавляем её в результат
        result.push_back(task);
    }

    return result;
}