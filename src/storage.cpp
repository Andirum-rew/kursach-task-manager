/*
#include "storage.h"
#include <utility>
#include <exception>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

using json = nlohmann::json;

// --------------------------------------------------
// Вспомогательные функции
// --------------------------------------------------

// Удаляет пробелы в начале и конце строки
std::string trim(const std::string& str) {
    const std::string whitespace = " \t\r\n";

    const size_t first = str.find_first_not_of(whitespace);

    if (first == std::string::npos) {
        return "";
    }

    const size_t last = str.find_last_not_of(whitespace);

    return str.substr(first, last - first + 1);
}

// Проверяет, является ли год високосным
bool isLeapYear(int year) {
    return (year % 400 == 0) ||
           (year % 4 == 0 && year % 100 != 0);
}

// Проверяет дату в формате YYYY-MM-DD
bool isValidDate(const std::string& date) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }

    // Проверяем, что остальные символы — цифры
    for (size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) {
            continue;
        }

        if (!std::isdigit(static_cast<unsigned char>(date[i]))) {
            return false;
        }
    }

    int year = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(5, 2));
    int day = std::stoi(date.substr(8, 2));

    if (year < 1 || month < 1 || month > 12) {
        return false;
    }

    const int daysInMonth[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    int maxDay = daysInMonth[month - 1];

    if (month == 2 && isLeapYear(year)) {
        maxDay = 29;
    }

    return day >= 1 && day <= maxDay;
}

// Преобразует строку в целое число
bool parseInt(const std::string& str, int& value) {
    std::string cleaned = trim(str);

    if (cleaned.empty()) {
        return false;
    }

    try {
        size_t pos = 0;
        value = std::stoi(cleaned, &pos);

        return pos == cleaned.size();
    }
    catch (...) {
        return false;
    }
}

// Читает одну CSV-запись из потока.
// Запись может занимать несколько физических строк,
// если перенос строки находится внутри кавычек.
bool readCSVRecord(
    std::istream& input,
    std::vector<std::string>& fields,
    bool& malformed
) {
    fields.clear();
    malformed = false;

    std::string field;

    bool insideQuotes = false;
    bool afterClosingQuote = false;
    bool hasAnyChar = false;

    char c;

    while (input.get(c)) {
        hasAnyChar = true;

        // Мы находимся внутри поля в кавычках
        if (insideQuotes) {
            if (c == '"') {
                // Две кавычки подряд означают одну кавычку в тексте
                if (input.peek() == '"') {
                    input.get(c);
                    field += '"';
                }
                else {
                    // Закрываем поле
                    insideQuotes = false;
                    afterClosingQuote = true;
                }
            }
            else {
                // Внутри кавычек разрешены запятые и переносы строк
                field += c;
            }
        }

        // Кавычка уже закрыта.
        // После неё разрешены только запятая или конец записи.
        else if (afterClosingQuote) {
            if (c == ',') {
                fields.push_back(field);
                field.clear();
                afterClosingQuote = false;
            }
            else if (c == '\n') {
                fields.push_back(field);
                return true;
            }
             else if (c == '\r' && input.peek() == '\n') {
                // Перенос строки CRLF (Windows): пропускаем '\r\n'.
                input.get(c);
                fields.push_back(field);
                return true;
            }

            else {
                malformed = true;
                return false;
            }
        }

        // Обычное поле без кавычек
        else {
            if (c == '"') {
                // Кавычка может открывать поле только в его начале
                if (!field.empty()) {
                    malformed = true;
                    return false;
                }

                insideQuotes = true;
            }
            else if (c == ',') {
                fields.push_back(field);
                field.clear();
            }
            else if (c == '\n') {
                fields.push_back(field);
                return true;
            }
            else if (c == '\r' && input.peek() == '\n') {
                // Перенос строки CRLF (Windows): не добавляем '\r' в поле.
                input.get(c);
                fields.push_back(field);
                return true;
            }
            else {
                field += c;
            }
        }
    }

    // Проверяем состояние при достижении конца файла

    if (insideQuotes) {
        malformed = true;
        return false;
    }

    // Если файл закончился до чтения каких-либо символов,
    // новых записей больше нет.
    if (!hasAnyChar) {
        return false;
    }

    fields.push_back(field);
    return true;
}



// Подготавливает текстовое поле для записи в CSV
std::string escapeCSV(const std::string& value) {
    bool needsQuotes =
        value.find(',') != std::string::npos ||
        value.find('"') != std::string::npos ||
        value.find('\n') != std::string::npos ||
        value.find('\r') != std::string::npos;

    if (!needsQuotes) {
        return value;
    }

    std::string result = "\"";

    for (char c : value) {
        if (c == '"') {
            result += "\"\"";
        }
        else {
            result += c;
        }
    }

    result += '"';
    return result;
}

// --------------------------------------------------
// Проверка одной задачи
// --------------------------------------------------

bool validateTask(const Task& task, std::string& error) {
    if (task.id <= 0) {
        error = "ID задачи должен быть положительным числом.";
        return false;
    }

    if (trim(task.name).empty()) {
        error = "Название задачи не может быть пустым.";
        return false;
    }

    if (task.priority < 1 || task.priority > 5) {
        error = "Приоритет должен быть от 1 до 5.";
        return false;
    }

    if (!isValidDate(task.deadline)) {
        error = "Некорректная дата. Используйте формат YYYY-MM-DD.";
        return false;
    }

    // Проверяем теги
    std::unordered_set<std::string> usedTags;

    for (const std::string& tag : task.tags) {
        std::string cleanedTag = trim(tag);

        if (cleanedTag.empty()) {
            error = "Тег не может быть пустым.";
            return false;
        }

        if (!usedTags.insert(cleanedTag).second) {
            error = "Обнаружен повторяющийся тег: " + cleanedTag;
            return false;
        }
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// Проверка списка задач
// --------------------------------------------------

bool validateTasks(const std::vector<Task>& tasks,
                   std::string& error) {
    std::unordered_set<int> usedIds;

    for (const Task& task : tasks) {
        if (!validateTask(task, error)) {
            error = "Задача с ID " + std::to_string(task.id) +
                    ": " + error;
            return false;
        }

        if (!usedIds.insert(task.id).second) {
            error = "Обнаружен повторяющийся ID: " +
                    std::to_string(task.id);
            return false;
        }
    }

    error.clear();
    return true;
}


// --------------------------------------------------
// Загрузка задач из CSV
// --------------------------------------------------

bool loadTasksFromCSV(const std::string& path,
                      std::vector<Task>& tasks,
                      std::string& error) {
    std::ifstream file(path);

    if (!file.is_open()) {
        error = "Не удалось открыть CSV-файл: " + path;
        return false;
    }

    std::vector<Task> loadedTasks;
    std::vector<std::string> fields;

    int recordNumber = 0;
    bool malformed = false;

    // --------------------------------------------------
    // Проверяем заголовок
    // --------------------------------------------------

    if (!readCSVRecord(file, fields, malformed)) {
        if (malformed) {
            error = "Некорректный заголовок CSV.";
        }
        else {
            error = "CSV-файл пуст.";
        }

        return false;
    }

    ++recordNumber;

    // Убираем UTF-8 BOM из первого поля заголовка
    if (!fields.empty() &&
        fields[0].size() >= 3 &&
        static_cast<unsigned char>(fields[0][0]) == 0xEF &&
        static_cast<unsigned char>(fields[0][1]) == 0xBB &&
        static_cast<unsigned char>(fields[0][2]) == 0xBF) {
        fields[0].erase(0, 3);
    }

    const std::vector<std::string> expectedHeader = {
    "id", "name", "priority", "status", "deadline", "tags"
};

    // Поддерживаем старый формат из 5 столбцов
    // и новый формат из 6 столбцов.
    if (fields.size() != 5 && fields.size() != 6) {
        error = "Некорректный заголовок CSV.";
        return false;
    }

    for (size_t i = 0; i < fields.size(); ++i) {
        if (trim(fields[i]) != expectedHeader[i]) {
            error = "Неверный заголовок CSV.";
            return false;
        }
    }

    // --------------------------------------------------
    // Читаем записи с задачами
    // --------------------------------------------------

    while (true) {
        malformed = false;

        if (!readCSVRecord(file, fields, malformed)) {
            if (malformed) {
                error = "Некорректный формат CSV около записи " +
                        std::to_string(recordNumber + 1) + ".";
                return false;
            }

            // Достигнут конец файла
            break;
        }

        ++recordNumber;

        // Пропускаем пустые строки
        if (fields.size() == 1 && trim(fields[0]).empty()) {
            continue;
        }

        if (fields.size() != 5 && fields.size() != 6) {
            error = "Ошибка формата CSV в записи " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        Task task;

        // ID
        if (!parseInt(fields[0], task.id)) {
            error = "Некорректный ID в записи " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        // Название
        task.name = fields[1];

        // Приоритет
        if (!parseInt(fields[2], task.priority)) {
            error = "Некорректный приоритет в записи " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        // Статус
        std::string status = trim(fields[3]);

        if (status == "true") {
            task.status = true;
        }
        else if (status == "false") {
            task.status = false;
        }
        else {
            error = "Статус должен быть true или false. Запись " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        // Дата
        task.deadline = trim(fields[4]);

        // Читаем теги, если они присутствуют в CSV
        if (fields.size() == 6) {
            try {
                json tagsData = json::parse(fields[5]);

                if (!tagsData.is_array()) {
                    error = "Поле tags должно содержать JSON-массив.";
                    return false;
                }

                for (const auto& tag : tagsData) {
                    if (!tag.is_string()) {
                        error = "Каждый тег должен быть строкой.";
                        return false;
                    }

                    task.tags.push_back(tag.get<std::string>());
                }
            }
            catch (const json::exception&) {
                error = "Некорректный формат тегов в записи " +
                        std::to_string(recordNumber) + ".";
                return false;
            }
        }

        // Проверяем корректность задачи
        if (!validateTask(task, error)) {
            error = "Ошибка в записи " +
                    std::to_string(recordNumber) + ": " + error;
            return false;
        }

        loadedTasks.push_back(task);
    }

    // --------------------------------------------------
    // Проверяем весь список
    // --------------------------------------------------

    if (!validateTasks(loadedTasks, error)) {
        return false;
    }

    // Заменяем существующий список только после
    // успешного завершения всех проверок
    tasks = std::move(loadedTasks);

    error.clear();
    return true;
}




// --------------------------------------------------
// Загрузка задач из JSON
// --------------------------------------------------

bool loadTasksFromJSON(const std::string& path,
                       std::vector<Task>& tasks,
                       std::string& error) {
    std::ifstream file(path);

    if (!file.is_open()) {
        error = "Не удалось открыть JSON-файл: " + path;
        return false;
    }

    try {
        json data;
        file >> data;

        if (!data.is_array()) {
            error = "Корневой элемент JSON должен быть массивом.";
            return false;
        }

        std::vector<Task> loadedTasks;

        for (size_t i = 0; i < data.size(); ++i) {
            const json& item = data[i];

            if (!item.is_object()) {
                error = "Элемент JSON с индексом " +
                        std::to_string(i) + " должен быть объектом.";
                return false;
            }

            if (!item.contains("id") ||
                !item.contains("name") ||
                !item.contains("priority") ||
                !item.contains("status") ||
                !item.contains("deadline")) {
                error = "В задаче с индексом " + std::to_string(i) +
                        " отсутствует обязательное поле.";
                return false;
            }

            if (!item["id"].is_number_integer() ||
                !item["name"].is_string() ||
                !item["priority"].is_number_integer() ||
                !item["status"].is_boolean() ||
                !item["deadline"].is_string()) {
                error = "Некорректные типы полей в задаче с индексом " +
                        std::to_string(i) + ".";
                return false;
            }

            Task task;
            task.id = item["id"].get<int>();
            task.name = item["name"].get<std::string>();
            task.priority = item["priority"].get<int>();
            task.status = item["status"].get<bool>();
            task.deadline = item["deadline"].get<std::string>();

            // Загружаем теги, если поле присутствует
            if (item.contains("tags")) {
                if (!item["tags"].is_array()) {
                    error = "Поле tags должно быть массивом. Индекс: " +
                            std::to_string(i) + ".";
                    return false;
                }

                for (const auto& tag : item["tags"]) {
                    if (!tag.is_string()) {
                        error = "Каждый тег должен быть строкой. Индекс: " +
                                std::to_string(i) + ".";
                        return false;
                    }

                    task.tags.push_back(tag.get<std::string>());
                }
            }

            if (!validateTask(task, error)) {
                error = "Ошибка в задаче с индексом " +
                        std::to_string(i) + ": " + error;
                return false;
            }

            loadedTasks.push_back(task);
        }

        if (!validateTasks(loadedTasks, error)) {
            return false;
        }

        tasks = std::move(loadedTasks);

        error.clear();
        return true;
    }
    catch (const json::exception& e) {
        error = "Ошибка чтения JSON: " + std::string(e.what());
        return false;
    }
    catch (const std::exception& e) {
        error = "Ошибка обработки JSON: " + std::string(e.what());
        return false;
    }
}

// --------------------------------------------------
// Сохранение задач в CSV
// --------------------------------------------------

bool saveTasksToCSV(const std::vector<Task>& tasks,
                    const std::string& path,
                    std::string& error) {
    if (!validateTasks(tasks, error)) {
        return false;
    }

    std::ofstream file(path);

    if (!file.is_open()) {
        error = "Не удалось создать CSV-файл: " + path;
        return false;
    }

    //file << "id,name,priority,status,deadline\n";
    file << "id,name,priority,status,deadline,tags\n";

    for (const Task& task : tasks) {
        file << task.id << ','
            << escapeCSV(task.name) << ','
            << task.priority << ','
            << (task.status ? "true" : "false") << ','
            << task.deadline << ','
            << escapeCSV(json(task.tags).dump())
            << '\n';
    }

    if (!file.good()) {
        error = "Ошибка при записи CSV-файла.";
        return false;
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// Сохранение задач в JSON
// --------------------------------------------------

bool saveTasksToJSON(const std::vector<Task>& tasks,
                     const std::string& path,
                     std::string& error) {
    if (!validateTasks(tasks, error)) {
        return false;
    }

    json data = json::array();

    for (const Task& task : tasks) {
        data.push_back({
            {"id", task.id},
            {"name", task.name},
            {"priority", task.priority},
            {"status", task.status},
            {"deadline", task.deadline},
            {"tags", task.tags}
        });
    }

    std::ofstream file(path);

    if (!file.is_open()) {
        error = "Не удалось создать JSON-файл: " + path;
        return false;
    }

    try {
        file << data.dump(4);

        if (!file.good()) {
            error = "Ошибка при записи JSON-файла.";
            return false;
        }
    }
    catch (const json::exception& e) {
        error = "Ошибка формирования JSON: " + std::string(e.what());
        return false;
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// CRUD: добавление задачи
// --------------------------------------------------

bool addTask(std::vector<Task>& tasks,
             const Task& task,
             std::string& error) {
    if (!validateTask(task, error)) {
        return false;
    }

    for (const Task& existing : tasks) {
        if (existing.id == task.id) {
            error = "Задача с таким ID уже существует.";
            return false;
        }
    }

    tasks.push_back(task);

    error.clear();
    return true;
}

// --------------------------------------------------
// CRUD: изменение задачи
// --------------------------------------------------

bool updateTask(std::vector<Task>& tasks,
                int id,
                const Task& updatedTask,
                std::string& error) {
    if (updatedTask.id != id) {
        error = "ID изменяемой задачи не должен меняться.";
        return false;
    }

    if (!validateTask(updatedTask, error)) {
        return false;
    }

    for (Task& task : tasks) {
        if (task.id == id) {
            task = updatedTask;

            error.clear();
            return true;
        }
    }

    error = "Задача с ID " + std::to_string(id) + " не найдена.";
    return false;
}

// --------------------------------------------------
// CRUD: удаление задачи
// --------------------------------------------------

bool deleteTask(std::vector<Task>& tasks,
                int id,
                std::string& error) {
    for (auto it = tasks.begin(); it != tasks.end(); ++it) {
        if (it->id == id) {
            tasks.erase(it);

            error.clear();
            return true;
        }
    }

    error = "Задача с ID " + std::to_string(id) + " не найдена.";
    return false;
}

*/


#include "storage.h"
#include "text_utils.h"
#include <utility>
#include <exception>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

using json = nlohmann::json;

// --------------------------------------------------
// Вспомогательные функции
// --------------------------------------------------

// Проверяет, является ли год високосным
bool isLeapYear(int year) {
    return (year % 400 == 0) ||
           (year % 4 == 0 && year % 100 != 0);
}

// Проверяет дату в формате YYYY-MM-DD
bool isValidDate(const std::string& date) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }

    // Проверяем, что остальные символы — цифры
    for (size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) {
            continue;
        }

        if (!std::isdigit(static_cast<unsigned char>(date[i]))) {
            return false;
        }
    }

    int year = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(5, 2));
    int day = std::stoi(date.substr(8, 2));

    if (year < 1 || month < 1 || month > 12) {
        return false;
    }

    const int daysInMonth[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    int maxDay = daysInMonth[month - 1];

    if (month == 2 && isLeapYear(year)) {
        maxDay = 29;
    }

    return day >= 1 && day <= maxDay;
}

// Преобразует строку в целое число
bool parseInt(const std::string& str, int& value) {
    std::string cleaned = trim(str);

    if (cleaned.empty()) {
        return false;
    }

    try {
        size_t pos = 0;
        value = std::stoi(cleaned, &pos);

        return pos == cleaned.size();
    }
    catch (...) {
        return false;
    }
}

// Читает одну CSV-запись из потока.
// Запись может занимать несколько физических строк,
// если перенос строки находится внутри кавычек.
bool readCSVRecord(
    std::istream& input,
    std::vector<std::string>& fields,
    bool& malformed
) {
    fields.clear();
    malformed = false;

    std::string field;

    bool insideQuotes = false;
    bool afterClosingQuote = false;
    bool hasAnyChar = false;

    char c;

    while (input.get(c)) {
        hasAnyChar = true;

        // Мы находимся внутри поля в кавычках
        if (insideQuotes) {
            if (c == '"') {
                // Две кавычки подряд означают одну кавычку в тексте
                if (input.peek() == '"') {
                    input.get(c);
                    field += '"';
                }
                else {
                    // Закрываем поле
                    insideQuotes = false;
                    afterClosingQuote = true;
                }
            }
            else {
                // Внутри кавычек разрешены запятые и переносы строк
                field += c;
            }
        }

        // Кавычка уже закрыта.
        // После неё разрешены только запятая или конец записи.
        else if (afterClosingQuote) {
            if (c == ',') {
                fields.push_back(field);
                field.clear();
                afterClosingQuote = false;
            }
            else if (c == '\n') {
                fields.push_back(field);
                return true;
            }
             else if (c == '\r' && input.peek() == '\n') {
                // Перенос строки CRLF (Windows): пропускаем '\r\n'.
                input.get(c);
                fields.push_back(field);
                return true;
            }

            else {
                malformed = true;
                return false;
            }
        }

        // Обычное поле без кавычек
        else {
            if (c == '"') {
                // Кавычка может открывать поле только в его начале
                if (!field.empty()) {
                    malformed = true;
                    return false;
                }

                insideQuotes = true;
            }
            else if (c == ',') {
                fields.push_back(field);
                field.clear();
            }
            else if (c == '\n') {
                fields.push_back(field);
                return true;
            }
            else if (c == '\r' && input.peek() == '\n') {
                // Перенос строки CRLF (Windows): не добавляем '\r' в поле.
                input.get(c);
                fields.push_back(field);
                return true;
            }
            else {
                field += c;
            }
        }
    }

    // Проверяем состояние при достижении конца файла

    if (insideQuotes) {
        malformed = true;
        return false;
    }

    // Если файл закончился до чтения каких-либо символов,
    // новых записей больше нет.
    if (!hasAnyChar) {
        return false;
    }

    fields.push_back(field);
    return true;
}



// Подготавливает текстовое поле для записи в CSV
std::string escapeCSV(const std::string& value) {
    bool needsQuotes =
        value.find(',') != std::string::npos ||
        value.find('"') != std::string::npos ||
        value.find('\n') != std::string::npos ||
        value.find('\r') != std::string::npos;

    if (!needsQuotes) {
        return value;
    }

    std::string result = "\"";

    for (char c : value) {
        if (c == '"') {
            result += "\"\"";
        }
        else {
            result += c;
        }
    }

    result += '"';
    return result;
}

// --------------------------------------------------
// Проверка одной задачи
// --------------------------------------------------

bool validateTask(const Task& task, std::string& error) {
    if (task.id <= 0) {
        error = "ID задачи должен быть положительным числом.";
        return false;
    }

    if (trim(task.name).empty()) {
        error = "Название задачи не может быть пустым.";
        return false;
    }

    if (task.priority < 1 || task.priority > 5) {
        error = "Приоритет должен быть от 1 до 5.";
        return false;
    }

    if (!isValidDate(task.deadline)) {
        error = "Некорректная дата. Используйте формат YYYY-MM-DD.";
        return false;
    }

    // Проверяем теги
    std::unordered_set<std::string> usedTags;

    for (const std::string& tag : task.tags) {
        std::string cleanedTag = trim(tag);

        if (cleanedTag.empty()) {
            error = "Тег не может быть пустым.";
            return false;
        }

        if (!usedTags.insert(toLowerUtf8(cleanedTag)).second) {
            error = "Обнаружен повторяющийся тег: " + cleanedTag;
            return false;
        }
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// Проверка списка задач
// --------------------------------------------------

bool validateTasks(const std::vector<Task>& tasks,
                   std::string& error) {
    std::unordered_set<int> usedIds;

    for (const Task& task : tasks) {
        if (!validateTask(task, error)) {
            error = "Задача с ID " + std::to_string(task.id) +
                    ": " + error;
            return false;
        }

        if (!usedIds.insert(task.id).second) {
            error = "Обнаружен повторяющийся ID: " +
                    std::to_string(task.id);
            return false;
        }
    }

    error.clear();
    return true;
}


// --------------------------------------------------
// Загрузка задач из CSV
// --------------------------------------------------

bool loadTasksFromCSV(const std::string& path,
                      std::vector<Task>& tasks,
                      std::string& error) {
    std::ifstream file(path);

    if (!file.is_open()) {
        error = "Не удалось открыть CSV-файл: " + path;
        return false;
    }

    std::vector<Task> loadedTasks;
    std::vector<std::string> fields;

    int recordNumber = 0;
    bool malformed = false;

    // --------------------------------------------------
    // Проверяем заголовок
    // --------------------------------------------------

    if (!readCSVRecord(file, fields, malformed)) {
        if (malformed) {
            error = "Некорректный заголовок CSV.";
        }
        else {
            error = "CSV-файл пуст.";
        }

        return false;
    }

    ++recordNumber;

    // Убираем UTF-8 BOM из первого поля заголовка
    if (!fields.empty() &&
        fields[0].size() >= 3 &&
        static_cast<unsigned char>(fields[0][0]) == 0xEF &&
        static_cast<unsigned char>(fields[0][1]) == 0xBB &&
        static_cast<unsigned char>(fields[0][2]) == 0xBF) {
        fields[0].erase(0, 3);
    }

    const std::vector<std::string> expectedHeader = {
    "id", "name", "priority", "status", "deadline", "tags"
};

    // Поддерживаем старый формат из 5 столбцов
    // и новый формат из 6 столбцов.
    if (fields.size() != 5 && fields.size() != 6) {
        error = "Некорректный заголовок CSV.";
        return false;
    }

    for (size_t i = 0; i < fields.size(); ++i) {
        if (trim(fields[i]) != expectedHeader[i]) {
            error = "Неверный заголовок CSV.";
            return false;
        }
    }

    // --------------------------------------------------
    // Читаем записи с задачами
    // --------------------------------------------------

    while (true) {
        malformed = false;

        if (!readCSVRecord(file, fields, malformed)) {
            if (malformed) {
                error = "Некорректный формат CSV около записи " +
                        std::to_string(recordNumber + 1) + ".";
                return false;
            }

            // Достигнут конец файла
            break;
        }

        ++recordNumber;

        // Пропускаем пустые строки
        if (fields.size() == 1 && trim(fields[0]).empty()) {
            continue;
        }

        if (fields.size() != 5 && fields.size() != 6) {
            error = "Ошибка формата CSV в записи " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        Task task;

        // ID
        if (!parseInt(fields[0], task.id)) {
            error = "Некорректный ID в записи " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        // Название
        task.name = fields[1];

        // Приоритет
        if (!parseInt(fields[2], task.priority)) {
            error = "Некорректный приоритет в записи " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        // Статус
        std::string status = trim(fields[3]);

        if (status == "true") {
            task.status = true;
        }
        else if (status == "false") {
            task.status = false;
        }
        else {
            error = "Статус должен быть true или false. Запись " +
                    std::to_string(recordNumber) + ".";
            return false;
        }

        // Дата
        task.deadline = trim(fields[4]);

        // Читаем теги, если они присутствуют в CSV
        if (fields.size() == 6) {
            try {
                json tagsData = json::parse(fields[5]);

                if (!tagsData.is_array()) {
                    error = "Поле tags должно содержать JSON-массив.";
                    return false;
                }

                for (const auto& tag : tagsData) {
                    if (!tag.is_string()) {
                        error = "Каждый тег должен быть строкой.";
                        return false;
                    }

                    task.tags.push_back(tag.get<std::string>());
                }
            }
            catch (const json::exception&) {
                error = "Некорректный формат тегов в записи " +
                        std::to_string(recordNumber) + ".";
                return false;
            }
        }

        // Проверяем корректность задачи
        if (!validateTask(task, error)) {
            error = "Ошибка в записи " +
                    std::to_string(recordNumber) + ": " + error;
            return false;
        }

        loadedTasks.push_back(task);
    }

    // --------------------------------------------------
    // Проверяем весь список
    // --------------------------------------------------

    if (!validateTasks(loadedTasks, error)) {
        return false;
    }

    // Заменяем существующий список только после
    // успешного завершения всех проверок
    tasks = std::move(loadedTasks);

    error.clear();
    return true;
}




// --------------------------------------------------
// Загрузка задач из JSON
// --------------------------------------------------

bool loadTasksFromJSON(const std::string& path,
                       std::vector<Task>& tasks,
                       std::string& error) {
    std::ifstream file(path);

    if (!file.is_open()) {
        error = "Не удалось открыть JSON-файл: " + path;
        return false;
    }

    try {
        json data;
        file >> data;

        if (!data.is_array()) {
            error = "Корневой элемент JSON должен быть массивом.";
            return false;
        }

        std::vector<Task> loadedTasks;

        for (size_t i = 0; i < data.size(); ++i) {
            const json& item = data[i];

            if (!item.is_object()) {
                error = "Элемент JSON с индексом " +
                        std::to_string(i) + " должен быть объектом.";
                return false;
            }

            if (!item.contains("id") ||
                !item.contains("name") ||
                !item.contains("priority") ||
                !item.contains("status") ||
                !item.contains("deadline")) {
                error = "В задаче с индексом " + std::to_string(i) +
                        " отсутствует обязательное поле.";
                return false;
            }

            if (!item["id"].is_number_integer() ||
                !item["name"].is_string() ||
                !item["priority"].is_number_integer() ||
                !item["status"].is_boolean() ||
                !item["deadline"].is_string()) {
                error = "Некорректные типы полей в задаче с индексом " +
                        std::to_string(i) + ".";
                return false;
            }

            Task task;
            task.id = item["id"].get<int>();
            task.name = item["name"].get<std::string>();
            task.priority = item["priority"].get<int>();
            task.status = item["status"].get<bool>();
            task.deadline = item["deadline"].get<std::string>();

            // Загружаем теги, если поле присутствует
            if (item.contains("tags")) {
                if (!item["tags"].is_array()) {
                    error = "Поле tags должно быть массивом. Индекс: " +
                            std::to_string(i) + ".";
                    return false;
                }

                for (const auto& tag : item["tags"]) {
                    if (!tag.is_string()) {
                        error = "Каждый тег должен быть строкой. Индекс: " +
                                std::to_string(i) + ".";
                        return false;
                    }

                    task.tags.push_back(tag.get<std::string>());
                }
            }

            if (!validateTask(task, error)) {
                error = "Ошибка в задаче с индексом " +
                        std::to_string(i) + ": " + error;
                return false;
            }

            loadedTasks.push_back(task);
        }

        if (!validateTasks(loadedTasks, error)) {
            return false;
        }

        tasks = std::move(loadedTasks);

        error.clear();
        return true;
    }
    catch (const json::exception& e) {
        error = "Ошибка чтения JSON: " + std::string(e.what());
        return false;
    }
    catch (const std::exception& e) {
        error = "Ошибка обработки JSON: " + std::string(e.what());
        return false;
    }
}

// --------------------------------------------------
// Сохранение задач в CSV
// --------------------------------------------------

bool saveTasksToCSV(const std::vector<Task>& tasks,
                    const std::string& path,
                    std::string& error) {
    if (!validateTasks(tasks, error)) {
        return false;
    }

    std::ofstream file(path);

    if (!file.is_open()) {
        error = "Не удалось создать CSV-файл: " + path;
        return false;
    }

    //file << "id,name,priority,status,deadline\n";
    file << "id,name,priority,status,deadline,tags\n";

    for (const Task& task : tasks) {
        file << task.id << ','
            << escapeCSV(task.name) << ','
            << task.priority << ','
            << (task.status ? "true" : "false") << ','
            << task.deadline << ','
            << escapeCSV(json(task.tags).dump())
            << '\n';
    }

    if (!file.good()) {
        error = "Ошибка при записи CSV-файла.";
        return false;
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// Сохранение задач в JSON
// --------------------------------------------------

bool saveTasksToJSON(const std::vector<Task>& tasks,
                     const std::string& path,
                     std::string& error) {
    if (!validateTasks(tasks, error)) {
        return false;
    }

    json data = json::array();

    for (const Task& task : tasks) {
        data.push_back({
            {"id", task.id},
            {"name", task.name},
            {"priority", task.priority},
            {"status", task.status},
            {"deadline", task.deadline},
            {"tags", task.tags}
        });
    }

    std::ofstream file(path);

    if (!file.is_open()) {
        error = "Не удалось создать JSON-файл: " + path;
        return false;
    }

    try {
        file << data.dump(4);

        if (!file.good()) {
            error = "Ошибка при записи JSON-файла.";
            return false;
        }
    }
    catch (const json::exception& e) {
        error = "Ошибка формирования JSON: " + std::string(e.what());
        return false;
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// CRUD: добавление задачи
// --------------------------------------------------

bool addTask(std::vector<Task>& tasks,
             const Task& task,
             std::string& error) {
    if (!validateTask(task, error)) {
        return false;
    }

    for (const Task& existing : tasks) {
        if (existing.id == task.id) {
            error = "Задача с таким ID уже существует.";
            return false;
        }
    }

    tasks.push_back(task);

    error.clear();
    return true;
}

// --------------------------------------------------
// CRUD: изменение задачи
// --------------------------------------------------

bool updateTask(std::vector<Task>& tasks,
                int id,
                const Task& updatedTask,
                std::string& error) {
    if (updatedTask.id != id) {
        error = "ID изменяемой задачи не должен меняться.";
        return false;
    }

    if (!validateTask(updatedTask, error)) {
        return false;
    }

    for (Task& task : tasks) {
        if (task.id == id) {
            task = updatedTask;

            error.clear();
            return true;
        }
    }

    error = "Задача с ID " + std::to_string(id) + " не найдена.";
    return false;
}

// --------------------------------------------------
// CRUD: удаление задачи
// --------------------------------------------------

bool deleteTask(std::vector<Task>& tasks,
                int id,
                std::string& error) {
    for (auto it = tasks.begin(); it != tasks.end(); ++it) {
        if (it->id == id) {
            tasks.erase(it);

            error.clear();
            return true;
        }
    }

    error = "Задача с ID " + std::to_string(id) + " не найдена.";
    return false;
}