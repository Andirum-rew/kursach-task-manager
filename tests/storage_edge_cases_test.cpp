
#include "storage.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// --------------------------------------------------
// Вспомогательные функции для тестирования
// --------------------------------------------------

int passed = 0;
int failed = 0;

void check(bool condition, const std::string& testName) {
    if (condition) {
        std::cout << "[OK] " << testName << '\n';
        ++passed;
    }
    else {
        std::cout << "[FAIL] " << testName << '\n';
        ++failed;
    }
}

Task makeTask(
    int id,
    const std::string& name,
    int priority,
    bool status,
    const std::string& deadline,
    const std::vector<std::string>& tags = {}
) {
    Task task;
    task.id = id;
    task.name = name;
    task.priority = priority;
    task.status = status;
    task.deadline = deadline;
    task.tags = tags;
    return task;
}

bool sameTask(const Task& a, const Task& b) {
    return a.id == b.id &&
           a.name == b.name &&
           a.priority == b.priority &&
           a.status == b.status &&
           a.deadline == b.deadline &&
           a.tags == b.tags;
}

bool sameTasks(
    const std::vector<Task>& a,
    const std::vector<Task>& b
) {
    if (a.size() != b.size()) {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i) {
        if (!sameTask(a[i], b[i])) {
            return false;
        }
    }

    return true;
}

bool writeFile(
    const std::string& path,
    const std::string& content
) {
    std::ofstream file(path, std::ios::binary);

    if (!file.is_open()) {
        return false;
    }

    file << content;
    return file.good();
}

void removeTestFiles() {
    std::remove("edge_empty.csv");
    std::remove("edge_header_only.csv");
    std::remove("edge_bad_header.csv");
    std::remove("edge_bad_row.csv");
    std::remove("edge_bad_status.csv");
    std::remove("edge_duplicate.csv");
    std::remove("edge_quoted.csv");
    std::remove("edge_multiline.csv");
    std::remove("edge_bad_quote_after.csv");
    std::remove("edge_bad_quote_inside.csv");
    std::remove("edge_unclosed_quote.csv");
    std::remove("edge_crlf.csv");

    std::remove("edge_empty.json");
    std::remove("edge_bad_json.json");
    std::remove("edge_wrong_root.json");
    std::remove("edge_missing_field.json");
    std::remove("edge_wrong_type.json");
    std::remove("edge_duplicate.json");
    std::remove("edge_bad_date.json");

    std::remove("edge_roundtrip.csv");
    std::remove("edge_roundtrip.json");

    std::remove("edge_legacy.csv");
    std::remove("edge_bom.csv");
    std::remove("edge_tags.csv");
    std::remove("edge_tags.json");
    std::remove("edge_tags_roundtrip.csv");
    std::remove("edge_tags_roundtrip.json");
}

// --------------------------------------------------
// 1. Проверка валидации задач
// --------------------------------------------------

void testValidation() {
    std::cout << "\n=== VALIDATION TESTS ===\n";

    std::string error;

    Task valid = makeTask(
        1, "Test task", 3, false, "2026-11-15"
    );

    check(
        validateTask(valid, error),
        "Valid task accepted"
    );

    check(
        error.empty(),
        "Error cleared after successful validation"
    );

    Task zeroId = valid;
    zeroId.id = 0;

    check(
        !validateTask(zeroId, error),
        "Zero ID rejected"
    );

    Task negativeId = valid;
    negativeId.id = -1;

    check(
        !validateTask(negativeId, error),
        "Negative ID rejected"
    );

    Task emptyName = valid;
    emptyName.name = "";

    check(
        !validateTask(emptyName, error),
        "Empty task name rejected"
    );

    Task spacesName = valid;
    spacesName.name = "   \t  ";

    check(
        !validateTask(spacesName, error),
        "Task name containing only whitespace rejected"
    );

    Task lowPriority = valid;
    lowPriority.priority = 0;

    check(
        !validateTask(lowPriority, error),
        "Priority below minimum rejected"
    );

    Task highPriority = valid;
    highPriority.priority = 6;

    check(
        !validateTask(highPriority, error),
        "Priority above maximum rejected"
    );

    Task minPriority = valid;
    minPriority.priority = 1;

    check(
        validateTask(minPriority, error),
        "Minimum priority accepted"
    );

    Task maxPriority = valid;
    maxPriority.priority = 5;

    check(
        validateTask(maxPriority, error),
        "Maximum priority accepted"
    );

    Task leapYear = valid;
    leapYear.deadline = "2024-02-29";

    check(
        validateTask(leapYear, error),
        "February 29 in leap year accepted"
    );

    Task notLeapYear = valid;
    notLeapYear.deadline = "2025-02-29";

    check(
        !validateTask(notLeapYear, error),
        "February 29 in non-leap year rejected"
    );

    Task centuryLeapYear = valid;
    centuryLeapYear.deadline = "2000-02-29";

    check(
        validateTask(centuryLeapYear, error),
        "Year 2000 recognized as leap year"
    );

    Task centuryNotLeapYear = valid;
    centuryNotLeapYear.deadline = "1900-02-29";

    check(
        !validateTask(centuryNotLeapYear, error),
        "Year 1900 recognized as non-leap year"
    );

    Task invalidDay = valid;
    invalidDay.deadline = "2026-02-30";

    check(
        !validateTask(invalidDay, error),
        "Nonexistent calendar date rejected"
    );

    Task invalidMonth = valid;
    invalidMonth.deadline = "2026-13-10";

    check(
        !validateTask(invalidMonth, error),
        "Invalid month rejected"
    );

    Task invalidFormat = valid;
    invalidFormat.deadline = "10-11-2026";

    check(
        !validateTask(invalidFormat, error),
        "Incorrect date format rejected"
    );

    Task yearZero = valid;
    yearZero.deadline = "0000-01-01";

    check(
        !validateTask(yearZero, error),
        "Year zero rejected"
    );

    std::vector<Task> duplicateTasks = {
        valid,
        valid
    };

    check(
        !validateTasks(duplicateTasks, error),
        "Duplicate IDs in task list rejected"
    );

    std::vector<Task> emptyTasks;

    check(
        validateTasks(emptyTasks, error),
        "Empty task list accepted"
    );
}

// --------------------------------------------------
// 2. Проверка CSV
// --------------------------------------------------

void testCSV() {
    std::cout << "\n=== CSV TESTS ===\n";

    std::string error;

    std::vector<Task> tasks = {
        makeTask(100, "Existing task", 2, false, "2026-12-01")
    };

    const std::vector<Task> originalTasks = tasks;

    // Полностью пустой файл
    writeFile("edge_empty.csv", "");

    check(
        !loadTasksFromCSV("edge_empty.csv", tasks, error),
        "Empty CSV file rejected"
    );

    check(
        sameTasks(tasks, originalTasks),
        "Task list preserved after empty CSV error"
    );

    // Только заголовок, без задач
    writeFile(
        "edge_header_only.csv",
        "id,name,priority,status,deadline\n"
    );

    check(
        loadTasksFromCSV("edge_header_only.csv", tasks, error)
            && tasks.empty(),
        "CSV containing only header loaded as empty list"
    );

    // Неправильный заголовок
    writeFile(
        "edge_bad_header.csv",
        "id,title,priority,status,deadline\n"
    );

    check(
        !loadTasksFromCSV("edge_bad_header.csv", tasks, error),
        "Incorrect CSV header rejected"
    );

    // Неправильное количество полей
    writeFile(
        "edge_bad_row.csv",
        "id,name,priority,status,deadline\n"
        "1,Task,3,false\n"
    );

    check(
        !loadTasksFromCSV("edge_bad_row.csv", tasks, error),
        "CSV row with missing field rejected"
    );

    // Неправильный статус
    writeFile(
        "edge_bad_status.csv",
        "id,name,priority,status,deadline\n"
        "1,Task,3,done,2026-11-15\n"
    );

    check(
        !loadTasksFromCSV("edge_bad_status.csv", tasks, error),
        "Invalid CSV status rejected"
    );

    // Повторяющиеся ID
    writeFile(
        "edge_duplicate.csv",
        "id,name,priority,status,deadline\n"
        "1,Task A,3,false,2026-11-15\n"
        "1,Task B,2,true,2026-11-16\n"
    );

    check(
        !loadTasksFromCSV("edge_duplicate.csv", tasks, error),
        "Duplicate IDs in CSV rejected"
    );

    // Запятые и кавычки внутри названия
    const std::string specialName =
        "Learn C++, then read \"Clean Code\"";

    std::vector<Task> specialTasks = {
        makeTask(10, specialName, 1, false, "2026-11-20")
    };

    check(
        saveTasksToCSV(
            specialTasks,
            "edge_quoted.csv",
            error
        ),
        "CSV with commas and quotes saved"
    );

    std::vector<Task> loadedSpecialTasks;

    check(
        loadTasksFromCSV(
            "edge_quoted.csv",
            loadedSpecialTasks,
            error
        ),
        "CSV with commas and quotes loaded"
    );

    check(
        sameTasks(specialTasks, loadedSpecialTasks),
        "CSV preserves commas and quotes in task name"
    );

    // Повторная проверка сохранности списка после ошибки
    tasks = originalTasks;

    check(
        !loadTasksFromCSV("edge_bad_row.csv", tasks, error)
            && sameTasks(tasks, originalTasks),
        "CSV loading error does not modify existing tasks"
    );
}

// --------------------------------------------------
// 2.1. Дополнительная проверка CSV
// --------------------------------------------------

void testCSVMultilineAndQuotes() {
    std::cout << "\n=== CSV MULTILINE AND QUOTES TESTS ===\n";

    std::string error;

    // ----------------------------------------------
    // 1. Переносы строк внутри названия задачи
    // ----------------------------------------------

    const std::string multilineName =
        "Prepare coursework\n"
        "Check the code\n"
        "Submit the report";

    std::vector<Task> originalTasks = {
        makeTask(
            20,
            multilineName,
            3,
            false,
            "2026-12-15"
        )
    };

    bool saved = saveTasksToCSV(
        originalTasks,
        "edge_multiline.csv",
        error
    );

    check(
        saved,
        "CSV with multiline task name saved"
    );

    std::vector<Task> loadedTasks;

    bool loaded = loadTasksFromCSV(
        "edge_multiline.csv",
        loadedTasks,
        error
    );

    check(
        loaded,
        "CSV with multiline task name loaded"
    );

    check(
        sameTasks(originalTasks, loadedTasks),
        "CSV preserves line breaks inside task name"
    );


        // ----------------------------------------------
    // 2. Проверка Windows-переносов строк CRLF
    // ----------------------------------------------

    // В первой задаче последнее поле deadline заключено в кавычки.
    // Во второй задаче последнее поле не заключено в кавычки.
    // Обе строки заканчиваются Windows-переносом \r\n.

    const std::string crlfCSV =
        "id,name,priority,status,deadline\r\n"
        "21,Quoted deadline,2,false,\"2026-12-20\"\r\n"
        "22,Unquoted deadline,3,false,2026-12-21\r\n";

    writeFile("edge_crlf.csv", crlfCSV);

    std::vector<Task> expectedCRLFTasks = {
        makeTask(21, "Quoted deadline", 2, false, "2026-12-20"),
        makeTask(22, "Unquoted deadline", 3, false, "2026-12-21")
    };

    std::vector<Task> loadedCRLFTasks;

    bool crlfLoaded = loadTasksFromCSV(
        "edge_crlf.csv",
        loadedCRLFTasks,
        error
    );

    check(
        crlfLoaded,
        "CSV with Windows CRLF line endings loaded"
    );

    check(
        sameTasks(expectedCRLFTasks, loadedCRLFTasks),
        "CSV correctly handles CRLF with quoted and unquoted last fields"
    );

    // ----------------------------------------------
    // 2. Текст после закрывающей кавычки
    // ----------------------------------------------

    writeFile(
        "edge_bad_quote_after.csv",
        "id,name,priority,status,deadline\n"
        "1,\"Task\"extra,3,false,2026-11-15\n"
    );

    std::vector<Task> tasks;

    check(
        !loadTasksFromCSV(
            "edge_bad_quote_after.csv",
            tasks,
            error
        ),
        "Text after closing quote rejected"
    );

    // ----------------------------------------------
    // 3. Кавычки внутри незаключенного в кавычки поля
    // ----------------------------------------------

    writeFile(
        "edge_bad_quote_inside.csv",
        "id,name,priority,status,deadline\n"
        "1,Task \"A\",3,false,2026-11-15\n"
    );

    check(
        !loadTasksFromCSV(
            "edge_bad_quote_inside.csv",
            tasks,
            error
        ),
        "Unexpected quote inside unquoted field rejected"
    );

    // ----------------------------------------------
    // 4. Незакрытая кавычка
    // ----------------------------------------------

    writeFile(
        "edge_unclosed_quote.csv",
        "id,name,priority,status,deadline\n"
        "1,\"Task,3,false,2026-11-15\n"
    );

    check(
        !loadTasksFromCSV(
            "edge_unclosed_quote.csv",
            tasks,
            error
        ),
        "Unclosed quote rejected"
    );
}

// --------------------------------------------------
// 3. Проверка JSON
// --------------------------------------------------

void testJSON() {
    std::cout << "\n=== JSON TESTS ===\n";

    std::string error;

    std::vector<Task> tasks = {
        makeTask(100, "Existing task", 2, false, "2026-12-01")
    };

    const std::vector<Task> originalTasks = tasks;

    // Пустой массив
    writeFile("edge_empty.json", "[]");

    check(
        loadTasksFromJSON("edge_empty.json", tasks, error)
            && tasks.empty(),
        "Empty JSON array accepted"
    );

    // Некорректный JSON
    writeFile("edge_bad_json.json", "{ invalid json }");

    tasks = originalTasks;

    check(
        !loadTasksFromJSON("edge_bad_json.json", tasks, error),
        "Malformed JSON rejected"
    );

    check(
        sameTasks(tasks, originalTasks),
        "Task list preserved after malformed JSON"
    );

    // Корневой элемент не является массивом
    writeFile(
        "edge_wrong_root.json",
        "{\"id\": 1}"
    );

    check(
        !loadTasksFromJSON("edge_wrong_root.json", tasks, error),
        "JSON object instead of array rejected"
    );

    // Отсутствует обязательное поле
    writeFile(
        "edge_missing_field.json",
        "[{\"id\":1,\"name\":\"Task\","
        "\"priority\":3,\"status\":false}]"
    );

    check(
        !loadTasksFromJSON("edge_missing_field.json", tasks, error),
        "JSON with missing field rejected"
    );

    // Неправильный тип поля
    writeFile(
        "edge_wrong_type.json",
        "[{\"id\":\"1\",\"name\":\"Task\","
        "\"priority\":3,\"status\":false,"
        "\"deadline\":\"2026-11-15\"}]"
    );

    check(
        !loadTasksFromJSON("edge_wrong_type.json", tasks, error),
        "JSON with incorrect field type rejected"
    );

    // Повторяющиеся ID
    writeFile(
        "edge_duplicate.json",
        "["
        "{\"id\":1,\"name\":\"Task A\","
        "\"priority\":3,\"status\":false,"
        "\"deadline\":\"2026-11-15\"},"
        "{\"id\":1,\"name\":\"Task B\","
        "\"priority\":2,\"status\":true,"
        "\"deadline\":\"2026-11-16\"}"
        "]"
    );

    check(
        !loadTasksFromJSON("edge_duplicate.json", tasks, error),
        "Duplicate IDs in JSON rejected"
    );

    // Некорректная дата
    writeFile(
        "edge_bad_date.json",
        "[{\"id\":1,\"name\":\"Task\","
        "\"priority\":3,\"status\":false,"
        "\"deadline\":\"2026-02-30\"}]"
    );

    check(
        !loadTasksFromJSON("edge_bad_date.json", tasks, error),
        "Invalid date in JSON rejected"
    );

    check(
        sameTasks(tasks, originalTasks),
        "Task list preserved after JSON validation errors"
    );
}

// --------------------------------------------------
// 4. Проверка сохранения и повторной загрузки
// --------------------------------------------------

void testRoundTrip() {
    std::cout << "\n=== ROUND-TRIP TESTS ===\n";

    std::string error;

    std::vector<Task> originalTasks = {
        makeTask(1, "Learn C++", 1, false, "2026-11-10"),
        makeTask(2, "Read \"Clean Code\"", 2, true, "2026-11-15"),
        makeTask(3, "Prepare, test and submit", 5, false, "2026-12-01")
    };

    // CSV
    bool csvSaved = saveTasksToCSV(
        originalTasks,
        "edge_roundtrip.csv",
        error
    );

    check(csvSaved, "Round-trip CSV saved");

    std::vector<Task> csvTasks;

    bool csvLoaded = loadTasksFromCSV(
        "edge_roundtrip.csv",
        csvTasks,
        error
    );

    check(csvLoaded, "Round-trip CSV loaded");

    check(
        sameTasks(originalTasks, csvTasks),
        "CSV round-trip preserves all task fields"
    );

    // JSON
    bool jsonSaved = saveTasksToJSON(
        originalTasks,
        "edge_roundtrip.json",
        error
    );

    check(jsonSaved, "Round-trip JSON saved");

    std::vector<Task> jsonTasks;

    bool jsonLoaded = loadTasksFromJSON(
        "edge_roundtrip.json",
        jsonTasks,
        error
    );

    check(jsonLoaded, "Round-trip JSON loaded");

    check(
        sameTasks(originalTasks, jsonTasks),
        "JSON round-trip preserves all task fields"
    );
}


// --------------------------------------------------
// 5. Валидация: срок обязателен, теги
// --------------------------------------------------

void testDeadlineRequiredAndTags() {
    std::cout << "\n=== DEADLINE AND TAG VALIDATION TESTS ===\n";

    std::string error;

    Task noDeadline = makeTask(1, "Task", 3, false, "");

    check(
        !validateTask(noDeadline, error) && !error.empty(),
        "Empty deadline rejected (deadline is required)"
    );

    Task spacesDeadline = makeTask(1, "Task", 3, false, "   ");

    check(
        !validateTask(spacesDeadline, error),
        "Deadline made of spaces rejected"
    );

    Task valid = makeTask(
        1, "Task", 3, false, "2026-11-15", {"Книги", "Личное"}
    );

    check(
        validateTask(valid, error),
        "Task with Cyrillic tags accepted"
    );

    Task withoutTags = valid;
    withoutTags.tags.clear();

    check(
        validateTask(withoutTags, error),
        "Task without tags accepted"
    );

    Task emptyTag = valid;
    emptyTag.tags = {"Книги", ""};

    check(!validateTask(emptyTag, error), "Empty tag rejected");

    Task blankTag = valid;
    blankTag.tags = {"   "};

    check(!validateTask(blankTag, error), "Tag made of spaces rejected");

    Task duplicateTag = valid;
    duplicateTag.tags = {"Книги", "Книги"};

    check(!validateTask(duplicateTag, error), "Duplicate tag rejected");

    Task duplicateCase = valid;
    duplicateCase.tags = {"Книги", "книги"};

    check(
        !validateTask(duplicateCase, error),
        "Tags differing only in case rejected"
    );

    Task duplicateSpaces = valid;
    duplicateSpaces.tags = {"Книги", "  Книги  "};

    check(
        !validateTask(duplicateSpaces, error),
        "Tags differing only in surrounding spaces rejected"
    );

    Task specialTags = valid;
    specialTags.tags = {"Книги, детективы", "\"Особый\" тег"};

    check(
        validateTask(specialTags, error),
        "Tags with comma and quotes accepted"
    );
}

// --------------------------------------------------
// 6. CRUD
// --------------------------------------------------

void testCRUD() {
    std::cout << "\n=== CRUD TESTS ===\n";

    std::vector<Task> tasks;
    std::string error;

    Task a = makeTask(1, "A", 1, false, "2026-12-01");

    check(
        addTask(tasks, a, error) && tasks.size() == 1,
        "addTask adds valid task"
    );

    check(
        !addTask(tasks, a, error) && tasks.size() == 1,
        "addTask rejects duplicate ID"
    );

    Task invalid = makeTask(2, "B", 9, false, "2026-12-01");

    check(
        !addTask(tasks, invalid, error) && tasks.size() == 1,
        "addTask rejects invalid task"
    );

    Task updated = a;
    updated.name = "A2";
    updated.tags = {"Книги"};

    check(
        updateTask(tasks, 1, updated, error)
            && tasks[0].name == "A2"
            && tasks[0].tags.size() == 1,
        "updateTask changes name and tags"
    );

    Task wrongId = updated;
    wrongId.id = 5;

    check(
        !updateTask(tasks, 1, wrongId, error),
        "updateTask rejects ID change"
    );

    check(
        !updateTask(
            tasks, 42, makeTask(42, "X", 1, false, "2026-12-01"), error
        ),
        "updateTask reports missing task"
    );

    Task invalidUpdate = updated;
    invalidUpdate.priority = 0;

    check(
        !updateTask(tasks, 1, invalidUpdate, error)
            && tasks[0].priority == 1,
        "updateTask with invalid data leaves task unchanged"
    );

    check(
        !deleteTask(tasks, 42, error) && tasks.size() == 1,
        "deleteTask reports missing task"
    );

    check(
        deleteTask(tasks, 1, error) && tasks.empty(),
        "deleteTask removes task"
    );
}

// --------------------------------------------------
// 7. CSV: старый формат, BOM, теги
// --------------------------------------------------

void testCSVTags() {
    std::cout << "\n=== CSV TAGS AND COMPATIBILITY TESTS ===\n";

    std::string error;
    std::vector<Task> tasks;

    // Старый формат без столбца tags
    writeFile(
        "edge_legacy.csv",
        "id,name,priority,status,deadline\n"
        "1,Task,3,false,2026-11-15\n"
    );

    check(
        loadTasksFromCSV("edge_legacy.csv", tasks, error)
            && tasks.size() == 1 && tasks[0].tags.empty(),
        "Legacy CSV without tags column loaded with empty tags"
    );

    // Метка BOM в начале файла
    writeFile(
        "edge_bom.csv",
        "\xEF\xBB\xBF"
        "id,name,priority,status,deadline,tags\n"
        "1,Task,3,false,2026-11-15,[]\n"
    );

    check(
        loadTasksFromCSV("edge_bom.csv", tasks, error) && tasks.size() == 1,
        "CSV starting with UTF-8 BOM loaded"
    );

    // Корректные теги в столбце tags
    writeFile(
        "edge_tags.csv",
        "id,name,priority,status,deadline,tags\n"
        "1,Task,3,false,2026-11-15,\"[\"\"Книги\"\",\"\"Личное\"\"]\"\n"
    );

    check(
        loadTasksFromCSV("edge_tags.csv", tasks, error)
            && tasks.size() == 1
            && tasks[0].tags == std::vector<std::string>({"Книги", "Личное"}),
        "CSV tags column loaded"
    );

    // Некорректные значения в столбце tags
    struct BadTags {
        const char* name;
        const char* column;
    };

    const BadTags badTags[] = {
        {"tags are not JSON", "Книги"},
        {"tags are not an array", "\"{\"\"a\"\": 1}\""},
        {"tag is not a string", "\"[1,2]\""},
        {"tag is empty", "\"[\"\"Книги\"\",\"\"   \"\"]\""},
        {"tag is duplicated", "\"[\"\"Книги\"\",\"\"Книги\"\"]\""},
        {"tags differ only in case", "\"[\"\"Книги\"\",\"\"книги\"\"]\""}
    };

    for (const BadTags& bad : badTags) {
        tasks = {makeTask(100, "Existing", 2, false, "2026-12-01")};

        writeFile(
            "edge_tags.csv",
            std::string("id,name,priority,status,deadline,tags\n")
                + "1,Task,3,false,2026-11-15," + bad.column + "\n"
        );

        check(
            !loadTasksFromCSV("edge_tags.csv", tasks, error)
                && !error.empty()
                && tasks.size() == 1 && tasks[0].id == 100,
            std::string("CSV rejected and list unchanged: ") + bad.name
        );
    }
}

// --------------------------------------------------
// 8. JSON: теги
// --------------------------------------------------

void testJSONTags() {
    std::cout << "\n=== JSON TAGS TESTS ===\n";

    std::string error;
    std::vector<Task> tasks;

    // Поле tags необязательно
    writeFile(
        "edge_tags.json",
        "[{\"id\":1,\"name\":\"Task\",\"priority\":3,"
        "\"status\":false,\"deadline\":\"2026-11-15\"}]"
    );

    check(
        loadTasksFromJSON("edge_tags.json", tasks, error)
            && tasks.size() == 1 && tasks[0].tags.empty(),
        "JSON without tags field loaded with empty tags"
    );

    struct BadTags {
        const char* name;
        const char* value;
    };

    const BadTags badTags[] = {
        {"tags is a string", "\"Книги\""},
        {"tag is a number", "[1]"},
        {"tag is empty", "[\"Книги\", \"  \"]"},
        {"tag is duplicated", "[\"Книги\", \"Книги\"]"},
        {"tags differ only in case", "[\"Книги\", \"книги\"]"}
    };

    for (const BadTags& bad : badTags) {
        tasks = {makeTask(100, "Existing", 2, false, "2026-12-01")};

        writeFile(
            "edge_tags.json",
            std::string("[{\"id\":1,\"name\":\"Task\",\"priority\":3,")
                + "\"status\":false,\"deadline\":\"2026-11-15\",\"tags\":"
                + bad.value + "}]"
        );

        check(
            !loadTasksFromJSON("edge_tags.json", tasks, error)
                && !error.empty()
                && tasks.size() == 1 && tasks[0].id == 100,
            std::string("JSON rejected and list unchanged: ") + bad.name
        );
    }
}

// --------------------------------------------------
// 9. Сохранение и загрузка с тегами, кириллицей, спецсимволами
// --------------------------------------------------

void testRoundTripTags() {
    std::cout << "\n=== ROUND-TRIP WITH TAGS TESTS ===\n";

    std::string error;

    std::vector<Task> originalTasks = {
        makeTask(1, "Прочитать «Дюна»", 2, false, "2026-12-20",
                 {"Книги", "Личное"}),
        makeTask(2, "Название, с запятой и \"кавычками\"", 1, true,
                 "2026-11-30", {"Книги, детективы", "\"Особый\" тег"}),
        makeTask(3, "Строка 1\nстрока 2", 3, false, "2026-12-01", {}),
        makeTask(4, "Купить 🍎", 4, false, "2026-12-05", {"Дом"})
    };

    check(
        saveTasksToCSV(originalTasks, "edge_tags_roundtrip.csv", error),
        "CSV with tags saved"
    );

    std::vector<Task> csvTasks;

    check(
        loadTasksFromCSV("edge_tags_roundtrip.csv", csvTasks, error)
            && sameTasks(originalTasks, csvTasks),
        "CSV round-trip preserves tags, Cyrillic, quotes and line breaks"
    );

    check(
        saveTasksToJSON(originalTasks, "edge_tags_roundtrip.json", error),
        "JSON with tags saved"
    );

    std::vector<Task> jsonTasks;

    check(
        loadTasksFromJSON("edge_tags_roundtrip.json", jsonTasks, error)
            && sameTasks(originalTasks, jsonTasks),
        "JSON round-trip preserves tags, Cyrillic, quotes and line breaks"
    );

    check(
        sameTasks(csvTasks, jsonTasks),
        "CSV and JSON give identical tasks"
    );

    // Нельзя сохранить некорректный список
    std::vector<Task> invalid = {
        makeTask(1, "A", 1, false, "2026-12-01"),
        makeTask(1, "B", 1, false, "2026-12-01")
    };

    check(
        !saveTasksToCSV(invalid, "edge_tags_roundtrip.csv", error)
            && !saveTasksToJSON(invalid, "edge_tags_roundtrip.json", error),
        "Saving a list with duplicate IDs is rejected"
    );
}

// --------------------------------------------------
// Главная функция
// --------------------------------------------------


static void testGenerateNextIdAndDates() {
    std::vector<Task> tasks;
    check(generateNextId(tasks) == 1, "generateNextId: empty list gives 1");

    tasks.push_back(makeTask(5, "A", 1, false, "2026-12-01"));
    tasks.push_back(makeTask(2, "B", 1, false, "2026-12-01"));
    check(generateNextId(tasks) == 6, "generateNextId: max + 1");

    std::string error;
    Task t = makeTask(generateNextId(tasks), "C", 2, false, "2026-12-02");
    check(addTask(tasks, t, error) && generateNextId(tasks) == 7,
          "generateNextId: id is accepted by addTask");

    tasks.push_back(makeTask(2147483647, "Max", 1, false, "2026-12-01"));
    check(generateNextId(tasks) == 0, "generateNextId: INT_MAX gives 0 (no free id)");

    check(isValidDate("2026-12-31"), "isValidDate: normal date");
    check(isValidDate("2024-02-29"), "isValidDate: leap day 2024");
    check(!isValidDate("2026-02-29"), "isValidDate: no leap day in 2026");
    check(!isValidDate("1900-02-29"), "isValidDate: 1900 is not leap");
    check(isValidDate("2000-02-29"), "isValidDate: 2000 is leap");
    check(!isValidDate("2026-13-01"), "isValidDate: month 13");
    check(!isValidDate("2026-04-31"), "isValidDate: April 31");
    check(!isValidDate("2026-1-01"), "isValidDate: wrong format");
    check(!isValidDate(""), "isValidDate: empty");
}

int main() {
    std::cout << "=== STORAGE EDGE CASE TESTS ===\n";

    removeTestFiles();

    testValidation();
    testCSV();
    testCSVMultilineAndQuotes();
    testJSON();
    testRoundTrip();
    testDeadlineRequiredAndTags();
    testCRUD();
    testCSVTags();
    testJSONTags();
    testRoundTripTags();
    testGenerateNextIdAndDates();

    removeTestFiles();

    std::cout << "\n================================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "================================\n";

    if (failed > 0) {
        std::cout << "\nSome tests failed.\n";
        return 1;
    }

    std::cout << "\nAll edge case tests passed!\n";
    return 0;
}
