#include "users.h"

#include "crypto.h"
#include "storage.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

static int passed = 0;
static int failed = 0;

static void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[OK] " << name << '\n';
        ++passed;
    }
    else {
        std::cout << "[FAIL] " << name << '\n';
        ++failed;
    }
}

static void writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path, std::ios::binary);
    file << content;
}

static std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

// Быстрое хеширование для тестов (стоимость 100 итераций вместо 10000).
static const int TEST_ITERATIONS = 100;
static const long long TTL = 3600;

struct Fixture {
    long long fakeNow = 1000000;
    UserStore store;

    Fixture() : store(TEST_ITERATIONS, TTL, [this]() { return fakeNow; }) {}
};

static AuthStatus registerUser(UserStore& store, const std::string& login,
                               const std::string& password, int* id = nullptr,
                               std::string* message = nullptr) {
    int userId = 0;
    std::string text;
    AuthStatus status = store.registerUser(login, password, userId, text);
    if (id) *id = userId;
    if (message) *message = text;
    return status;
}

static AuthStatus loginUser(UserStore& store, const std::string& login,
                            const std::string& password, std::string* token = nullptr,
                            std::string* message = nullptr, int* id = nullptr) {
    std::string t;
    std::string text;
    int userId = 0;
    AuthStatus status = store.login(login, password, t, userId, text);
    if (token) *token = t;
    if (message) *message = text;
    if (id) *id = userId;
    return status;
}

// --------------------------------------------------
// 1. Проверка логина и пароля
// --------------------------------------------------

static void testValidation() {
    std::cout << "\n=== LOGIN AND PASSWORD VALIDATION ===\n";

    std::string error;

    check(validateLogin("anna", error), "login: normal login accepted");
    check(validateLogin("abc", error), "login: 3 characters accepted");
    check(validateLogin(std::string(32, 'a'), error), "login: 32 characters accepted");
    check(!validateLogin("ab", error) && !error.empty(), "login: 2 characters rejected");
    check(!validateLogin(std::string(33, 'a'), error), "login: 33 characters rejected");
    check(!validateLogin("", error), "login: empty rejected");
    check(!validateLogin("an na", error), "login: space rejected");
    check(!validateLogin("анна", error), "login: Cyrillic rejected");
    check(!validateLogin("anna@mail", error), "login: '@' rejected");
    check(!validateLogin("_anna", error), "login: starting with '_' rejected");
    check(validateLogin("a_n-n.a1", error), "login: _ - . and digits accepted");

    check(validatePassword("password1", error), "password: normal password accepted");
    check(validatePassword("12345678", error), "password: 8 characters accepted");
    check(validatePassword(std::string(32, 'x'), error), "password: 32 characters accepted");
    check(!validatePassword("1234567", error) && !error.empty(), "password: 7 characters rejected");
    check(!validatePassword(std::string(33, 'x'), error), "password: 33 characters rejected");
    check(validatePassword("пароль12", error), "password: 8 Cyrillic characters accepted");
    check(!validatePassword("пароль1", error), "password: 7 Cyrillic characters rejected (counted by characters, not bytes)");
    check(!validatePassword("pass\tword1", error), "password: control character rejected");
    check(validatePassword("pass word1", error), "password: inner space accepted");
}

// --------------------------------------------------
// 2. Регистрация
// --------------------------------------------------

static void testRegistration() {
    std::cout << "\n=== REGISTRATION ===\n";

    Fixture f;
    int id = 0;
    std::string message;

    check(registerUser(f.store, "anna", "password1", &id) == AuthStatus::Ok && id == 1,
          "register: first user gets ID 1");
    check(registerUser(f.store, "boris", "password2", &id) == AuthStatus::Ok && id == 2,
          "register: second user gets ID 2");
    check(f.store.userCount() == 2, "register: two users stored");

    check(registerUser(f.store, "anna", "password3", &id, &message) == AuthStatus::LoginTaken
              && id == 0 && !message.empty(),
          "register: duplicate login rejected");
    check(registerUser(f.store, "ANNA", "password3") == AuthStatus::LoginTaken,
          "register: login uniqueness ignores case");
    check(f.store.userCount() == 2, "register: rejected users are not stored");

    check(registerUser(f.store, "ab", "password3", nullptr, &message) == AuthStatus::InvalidInput
              && message.find("3 до 32") != std::string::npos,
          "register: short login gives a detailed message");
    check(registerUser(f.store, "carl", "short", nullptr, &message) == AuthStatus::InvalidInput
              && message.find("8 до 32") != std::string::npos,
          "register: short password gives a detailed message");
    check(registerUser(f.store, "carl1234", "carl1234", nullptr, &message) == AuthStatus::InvalidInput
              && !message.empty(),
          "register: password equal to login rejected");
    check(registerUser(f.store, "CARL1234", "carl1234") == AuthStatus::InvalidInput,
          "register: password equal to login rejected ignoring case");
    check(f.store.userCount() == 2, "register: invalid input is not stored");

    std::string login;
    check(f.store.getLogin(2, login) && login == "boris", "getLogin: existing user");
    check(!f.store.getLogin(99, login), "getLogin: unknown user");
}

// --------------------------------------------------
// 3. Вход
// --------------------------------------------------

static void testLogin() {
    std::cout << "\n=== LOGIN ===\n";

    Fixture f;
    registerUser(f.store, "Anna", "password1");

    std::string token;
    std::string message;
    int id = 0;

    check(loginUser(f.store, "Anna", "password1", &token, &message, &id) == AuthStatus::Ok
              && id == 1 && message.empty(),
          "login: correct login and password");
    check(token.size() == 64, "login: token has 64 hex characters");

    std::string bytes;
    check(fromHex(token, bytes), "login: token is hex");

    check(loginUser(f.store, "anna", "password1") == AuthStatus::Ok,
          "login: login is case-insensitive");
    check(loginUser(f.store, "Anna", "Password1") == AuthStatus::InvalidCredentials,
          "login: password is case-sensitive");

    std::string wrongPassword;
    std::string unknownLogin;
    std::string emptyFields;
    std::string shortPassword;

    check(loginUser(f.store, "Anna", "wrongpass1", &token, &wrongPassword, &id)
              == AuthStatus::InvalidCredentials && token.empty() && id == 0,
          "login: wrong password rejected, no token");
    check(loginUser(f.store, "nobody", "password1", &token, &unknownLogin)
              == AuthStatus::InvalidCredentials,
          "login: unknown login rejected");
    check(loginUser(f.store, "", "", &token, &emptyFields) == AuthStatus::InvalidCredentials,
          "login: empty login and password rejected");
    check(loginUser(f.store, "Anna", "123", &token, &shortPassword)
              == AuthStatus::InvalidCredentials,
          "login: too short password is just a wrong password");

    const std::string expected = "Неверный логин или пароль";

    check(wrongPassword == expected && unknownLogin == expected
              && emptyFields == expected && shortPassword == expected,
          "login: every failure gives exactly the message 'Неверный логин или пароль'");
    check(wrongPassword.find("символ") == std::string::npos
              && wrongPassword.find('8') == std::string::npos,
          "login: message does not mention password length requirements");
    check(std::string(INVALID_CREDENTIALS_MESSAGE) == expected,
          "login: constant INVALID_CREDENTIALS_MESSAGE has the required text");

    std::string t1;
    std::string t2;
    loginUser(f.store, "Anna", "password1", &t1);
    loginUser(f.store, "Anna", "password1", &t2);
    check(t1 != t2, "login: every login gives a new token");
}

// --------------------------------------------------
// 4. Сессии
// --------------------------------------------------

static void testSessions() {
    std::cout << "\n=== SESSIONS ===\n";

    Fixture f;
    registerUser(f.store, "anna", "password1");
    registerUser(f.store, "boris", "password2");

    std::string tokenAnna;
    std::string tokenBoris;
    loginUser(f.store, "anna", "password1", &tokenAnna);
    loginUser(f.store, "boris", "password2", &tokenBoris);

    int id = 0;

    check(f.store.authenticate(tokenAnna, id) == AuthStatus::Ok && id == 1,
          "session: token identifies its user (Anna)");
    check(f.store.authenticate(tokenBoris, id) == AuthStatus::Ok && id == 2,
          "session: token identifies its user (Boris)");
    check(f.store.authenticate("", id) == AuthStatus::Unauthorized && id == 0,
          "session: empty token rejected");
    check(f.store.authenticate("0123456789abcdef", id) == AuthStatus::Unauthorized,
          "session: unknown token rejected");
    check(f.store.authenticate(tokenAnna + "0", id) == AuthStatus::Unauthorized,
          "session: modified token rejected");

    // Срок действия
    f.fakeNow += TTL - 1;
    check(f.store.authenticate(tokenAnna, id) == AuthStatus::Ok,
          "session: valid until the last second");
    f.fakeNow += 1;
    check(f.store.authenticate(tokenAnna, id) == AuthStatus::Unauthorized,
          "session: expired after the time to live");
    check(f.store.sessionCount() == 0, "session: expired sessions are removed");

    // Выход
    loginUser(f.store, "anna", "password1", &tokenAnna);
    loginUser(f.store, "boris", "password2", &tokenBoris);
    f.store.logout(tokenAnna);
    check(f.store.authenticate(tokenAnna, id) == AuthStatus::Unauthorized,
          "logout: token stops working");
    check(f.store.authenticate(tokenBoris, id) == AuthStatus::Ok,
          "logout: other sessions are not affected");

    f.store.logout("unknown-token");
    f.store.logout(tokenAnna);
    check(f.store.sessionCount() == 1, "logout: unknown and repeated tokens are ignored");

    // Несколько сессий одного пользователя
    std::string a1;
    std::string a2;
    loginUser(f.store, "anna", "password1", &a1);
    loginUser(f.store, "anna", "password1", &a2);
    f.store.logout(a1);
    check(f.store.authenticate(a2, id) == AuthStatus::Ok && id == 1,
          "logout: second session of the same user stays valid");
}

// --------------------------------------------------
// 5. Хранение паролей и файл пользователей
// --------------------------------------------------

static void testPersistence() {
    std::cout << "\n=== PERSISTENCE ===\n";

    const std::string path = "users_test_users.json";

    Fixture f;
    registerUser(f.store, "anna", "password1");
    registerUser(f.store, "boris", "password1");   // тот же пароль, что у Анны

    std::string error;
    check(f.store.saveToFile(path, error), "save: users saved");

    const std::string content = readFile(path);
    check(content.find("password1") == std::string::npos,
          "save: password is not stored in the file");

    json data = json::parse(content);
    check(data.is_array() && data.size() == 2, "save: file contains two users");
    check(data[0]["hash"].get<std::string>().size() == 64
              && data[0]["salt"].get<std::string>().size() == 32,
          "save: hash is 64 hex characters, salt is 32");
    check(data[0]["salt"] != data[1]["salt"] && data[0]["hash"] != data[1]["hash"],
          "save: same password gives different salt and hash for different users");
    check(!fs::exists(path + ".tmp"), "save: temporary file is removed");

    // Загрузка в новое хранилище
    Fixture g;
    check(g.store.loadFromFile(path, error) && g.store.userCount() == 2, "load: users loaded");
    check(loginUser(g.store, "anna", "password1") == AuthStatus::Ok
              && loginUser(g.store, "boris", "password1") == AuthStatus::Ok,
          "load: login works with the loaded data");
    check(loginUser(g.store, "anna", "password2") == AuthStatus::InvalidCredentials,
          "load: wrong password still rejected");

    int id = 0;
    check(registerUser(g.store, "carl", "password3", &id) == AuthStatus::Ok && id == 3,
          "load: new user gets the next free ID");

    // Загрузка сбрасывает сессии
    std::string token;
    loginUser(g.store, "anna", "password1", &token);
    g.store.loadFromFile(path, error);
    check(g.store.authenticate(token, id) == AuthStatus::Unauthorized,
          "load: sessions are cleared (new login is required after restart)");

    // Некорректные файлы: загрузка отклоняется, данные не меняются
    const std::string good =
        "{\"id\":1,\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a')
        + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":100}";

    struct Bad {
        const char* name;
        std::string content;
    };

    const std::vector<Bad> bad = {
        {"not JSON", "{ invalid"},
        {"not an array", "{\"id\":1}"},
        {"empty file", ""},
        {"missing field", "[{\"id\":1,\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a') + "\"}]"},
        {"wrong type", "[{\"id\":\"1\",\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":100}]"},
        {"hash is not hex", "[{\"id\":1,\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"" + std::string(64, 'z') + "\",\"iterations\":100}]"},
        {"hash has wrong length", "[{\"id\":1,\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"abcd\",\"iterations\":100}]"},
        {"invalid login", "[{\"id\":1,\"login\":\"a\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":100}]"},
        {"ID is zero", "[{\"id\":0,\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":100}]"},
        {"duplicate ID", "[" + good + "," + "{\"id\":1,\"login\":\"boris\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":100}]"},
        {"duplicate login ignoring case", "[" + good + "," + "{\"id\":2,\"login\":\"ANNA\",\"salt\":\""
             + std::string(32, 'a') + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":100}]"},
        {"iterations is zero", "[{\"id\":1,\"login\":\"anna\",\"salt\":\"" + std::string(32, 'a')
             + "\",\"hash\":\"" + std::string(64, 'b') + "\",\"iterations\":0}]"}
    };

    for (const Bad& b : bad) {
        writeFile("users_test_bad.json", b.content);

        std::string loadError;
        bool rejected = !g.store.loadFromFile("users_test_bad.json", loadError)
                        && !loadError.empty();
        bool unchanged = g.store.userCount() == 2
                         && loginUser(g.store, "anna", "password1") == AuthStatus::Ok;

        check(rejected && unchanged, std::string("load: rejected and data unchanged: ") + b.name);
    }

    check(!g.store.loadFromFile("users_test_missing.json", error) && !error.empty(),
          "load: missing file reported");

    std::remove(path.c_str());
    std::remove("users_test_bad.json");
}

// --------------------------------------------------
// 6. Данные пользователей не пересекаются
// --------------------------------------------------

static void testUserDataIsolation() {
    std::cout << "\n=== USER DATA ISOLATION ===\n";

    const std::string dataDir = "users_test_data";
    fs::remove_all(dataDir);

    std::string error;

    check(userTasksPath(dataDir, 1) != userTasksPath(dataDir, 2),
          "paths: different users have different task files");
    check(userTasksPath(dataDir, 7).find("7") != std::string::npos,
          "paths: path contains the user ID");

    check(ensureUserDataDir(dataDir, 1, error) && ensureUserDataDir(dataDir, 2, error),
          "directories created for two users");
    check(ensureUserDataDir(dataDir, 1, error), "directory creation is repeatable");

    std::vector<Task> annaTasks = {{1, "Прочитать «Дюна»", 2, false, "2026-12-20", {"Книги"}}};
    std::vector<Task> borisTasks = {{1, "Пройти Hades", 4, false, "2026-12-07", {"Игры"}},
                                    {2, "Купить хлеб", 3, true, "2026-12-08", {}}};

    check(saveTasksToJSON(annaTasks, userTasksPath(dataDir, 1), error)
              && saveTasksToJSON(borisTasks, userTasksPath(dataDir, 2), error),
          "each user's tasks saved to their own file");

    std::vector<Task> loadedAnna;
    std::vector<Task> loadedBoris;

    check(loadTasksFromJSON(userTasksPath(dataDir, 1), loadedAnna, error)
              && loadTasksFromJSON(userTasksPath(dataDir, 2), loadedBoris, error),
          "each user's tasks loaded from their own file");
    check(loadedAnna.size() == 1 && loadedAnna[0].name == "Прочитать «Дюна»",
          "user 1 sees only their own task");
    check(loadedBoris.size() == 2 && loadedBoris[0].name == "Пройти Hades",
          "user 2 sees only their own tasks");
    check(!loadTasksFromJSON(userTasksPath(dataDir, 3), loadedAnna, error),
          "user without data has no file");

    fs::remove_all(dataDir);
}

// --------------------------------------------------
// 7. Параллельная работа
// --------------------------------------------------

static void testConcurrency() {
    std::cout << "\n=== CONCURRENCY ===\n";

    UserStore store(TEST_ITERATIONS, TTL);

    const int threadCount = 8;
    std::vector<std::thread> threads;
    std::vector<int> statuses(threadCount, -1);
    std::vector<int> ids(threadCount, 0);

    for (int i = 0; i < threadCount; ++i) {
        threads.emplace_back([&, i]() {
            std::string message;
            statuses[i] = static_cast<int>(
                store.registerUser("user" + std::to_string(i), "password" + std::to_string(i),
                                   ids[i], message));
        });
    }
    for (std::thread& t : threads) t.join();

    bool allOk = true;
    for (int s : statuses) {
        if (s != static_cast<int>(AuthStatus::Ok)) allOk = false;
    }

    bool uniqueIds = true;
    for (int i = 0; i < threadCount; ++i) {
        for (int j = i + 1; j < threadCount; ++j) {
            if (ids[i] == ids[j]) uniqueIds = false;
        }
    }

    check(allOk && store.userCount() == static_cast<std::size_t>(threadCount),
          "8 parallel registrations succeed");
    check(uniqueIds, "parallel registrations get unique IDs");

    // Один и тот же логин из нескольких потоков: успешной должна быть ровно одна регистрация
    UserStore race(TEST_ITERATIONS, TTL);
    std::vector<std::thread> racers;
    std::vector<int> raceStatuses(6, -1);

    for (int i = 0; i < 6; ++i) {
        racers.emplace_back([&, i]() {
            int id = 0;
            std::string message;
            raceStatuses[i] = static_cast<int>(
                race.registerUser("samelogin", "password1", id, message));
        });
    }
    for (std::thread& t : racers) t.join();

    int successes = 0;
    for (int s : raceStatuses) {
        if (s == static_cast<int>(AuthStatus::Ok)) ++successes;
    }

    check(successes == 1 && race.userCount() == 1,
          "same login from 6 threads: exactly one registration succeeds");

    // Параллельные входы
    std::vector<std::thread> loginThreads;
    std::vector<std::string> tokens(threadCount);
    std::vector<int> loginStatuses(threadCount, -1);

    for (int i = 0; i < threadCount; ++i) {
        loginThreads.emplace_back([&, i]() {
            int id = 0;
            std::string message;
            loginStatuses[i] = static_cast<int>(
                store.login("user" + std::to_string(i), "password" + std::to_string(i),
                            tokens[i], id, message));
        });
    }
    for (std::thread& t : loginThreads) t.join();

    bool loginsOk = true;
    for (int i = 0; i < threadCount; ++i) {
        int id = 0;
        if (loginStatuses[i] != static_cast<int>(AuthStatus::Ok)
            || store.authenticate(tokens[i], id) != AuthStatus::Ok || id != ids[i]) {
            loginsOk = false;
        }
    }

    check(loginsOk, "8 parallel logins give working tokens of the right users");
}

int main() {
    std::cout << "=== USERS TEST ===\n";

    testValidation();
    testRegistration();
    testLogin();
    testSessions();
    testPersistence();
    testUserDataIsolation();
    testConcurrency();

    std::cout << "\nPassed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "\nAll users tests passed!\n";
        return 0;
    }

    return 1;
}
