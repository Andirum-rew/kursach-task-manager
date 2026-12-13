// HTTP-сервер Velnora (Role B). Маршруты описаны в API_CONTRACT.md и docs/openapi.yaml.
//
// Запуск:  task_server [--port 8080] [--host 0.0.0.0] [--data data] [--web frontend] [--docs docs]
#include "bst.h"
#include "dependency_graph.h"
#include "filters.h"
#include "search.h"
#include "sorting.h"
#include "statistics.h"
#include "storage.h"
#include "task.h"
#include "users.h"
#include "workspace.h"

#include <httplib/httplib.h>
#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

// ------------------------------------------------------------------ настройки

struct Config {
    std::string host = "0.0.0.0";
    int port = 8080;
    std::string dataDir = "data";
    std::string webDir = "frontend";
    std::string docsDir = "docs";
};

const char* const SESSION_COOKIE = "session";
const int SESSION_MAX_AGE = 24 * 60 * 60;

// ------------------------------------------------------------------ ответы

void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

void sendError(httplib::Response& res, int status, const std::string& code, const std::string& message) {
    sendJson(res, status, {{"error", {{"code", code}, {"message", message}}}});
}

void sendValidation(httplib::Response& res, const std::string& message) {
    sendError(res, 400, "VALIDATION_ERROR", message);
}

void sendNotFound(httplib::Response& res, const std::string& message) {
    sendError(res, 404, "NOT_FOUND", message);
}

void sendInternal(httplib::Response& res) {
    sendError(res, 500, "INTERNAL_ERROR", "Внутренняя ошибка сервера.");
}

json taskToJson(const Task& t) {
    return {{"id", t.id}, {"name", t.name}, {"priority", t.priority},
            {"status", t.status}, {"deadline", t.deadline}, {"tags", t.tags}};
}

json tasksToJson(const std::vector<Task>& tasks) {
    json arr = json::array();
    for (const Task& t : tasks) arr.push_back(taskToJson(t));
    return arr;
}

// ------------------------------------------------------------------ разбор значений

bool parseInt(const std::string& s, int& out) {
    if (s.empty() || s.size() > 10) return false;
    long long v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    if (v > 2147483647LL) return false;
    out = static_cast<int>(v);
    return true;
}

bool parseBool(const std::string& s, bool& out) {
    if (s == "true") { out = true; return true; }
    if (s == "false") { out = false; return true; }
    return false;
}

std::string todayString() {
    std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
    return buf;
}

long long microsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now() - start).count();
}

// Тело задачи. requireAll = true для POST; для PUT отсутствующие status и tags остаются прежними.
bool parseTaskBody(const std::string& body, Task& task, bool isUpdate, std::string& error) {
    json data = json::parse(body, nullptr, false);
    if (data.is_discarded() || !data.is_object()) {
        error = "Тело запроса должно быть JSON-объектом.";
        return false;
    }
    if (!data.contains("name") || !data["name"].is_string()) {
        error = "Поле name обязательно и должно быть строкой.";
        return false;
    }
    task.name = data["name"].get<std::string>();

    if (!data.contains("priority") || !data["priority"].is_number_integer()) {
        error = "Поле priority обязательно и должно быть целым числом от 1 до 5.";
        return false;
    }
    long long p = data["priority"].get<long long>();
    task.priority = (p < 1 || p > 5) ? 0 : static_cast<int>(p);   // 0 отклонит validateTask

    if (!data.contains("deadline") || !data["deadline"].is_string()) {
        error = "Поле deadline обязательно (формат YYYY-MM-DD).";
        return false;
    }
    task.deadline = data["deadline"].get<std::string>();

    if (data.contains("status")) {
        if (!data["status"].is_boolean()) {
            error = "Поле status должно быть true или false.";
            return false;
        }
        task.status = data["status"].get<bool>();
    } else if (!isUpdate) {
        task.status = false;
    }

    if (data.contains("tags")) {
        if (!data["tags"].is_array()) {
            error = "Поле tags должно быть массивом строк.";
            return false;
        }
        task.tags.clear();
        for (const auto& tag : data["tags"]) {
            if (!tag.is_string()) {
                error = "Каждый тег должен быть строкой.";
                return false;
            }
            task.tags.push_back(tag.get<std::string>());
        }
    } else if (!isUpdate) {
        task.tags.clear();
    }
    return true;
}

// ------------------------------------------------------------------ приложение

class App {
public:
    explicit App(const Config& cfg) : cfg_(cfg), users_() {}

    bool init(std::string& error) {
        std::error_code ec;
        fs::create_directories(cfg_.dataDir, ec);
        if (ec) {
            error = "Не удалось создать папку данных: " + cfg_.dataDir;
            return false;
        }
        if (fs::exists(usersFile())) {
            if (!users_.loadFromDatabase(usersFile(), error)) return false;
        } else {
            const auto legacy = (fs::path(cfg_.dataDir) / "users.json").string();
            if (fs::exists(legacy) && !users_.loadFromFile(legacy, error)) return false;
            if (!users_.saveToDatabase(usersFile(), error)) return false;
        }
        const char* ownerLogin = std::getenv("TASK_MANAGER_OWNER_LOGIN");
        return users_.initializeRoles(usersFile(), ownerLogin ? ownerLogin : "", ownerId_, error);
    }

    void registerRoutes(httplib::Server& svr) {
        svr.set_payload_max_length(8 * 1024 * 1024);
        svr.set_pre_routing_handler([](const httplib::Request& req, httplib::Response& res) {
            if (req.path.rfind("/api/", 0) != 0) return httplib::Server::HandlerResponse::Unhandled;
            res.set_header("Cache-Control", "no-store");
            const bool protectedWrite = req.method != "GET" && req.method != "HEAD" &&
                (req.path.rfind("/api/auth/", 0) == 0 || req.path.rfind("/api/admin/", 0) == 0 ||
                 req.path.rfind("/api/support", 0) == 0);
            if (protectedWrite && (req.get_header_value("Sec-Fetch-Site") == "cross-site" ||
                                   req.get_header_value("Sec-Fetch-Site") == "same-site")) {
                sendError(res, 403, "FORBIDDEN", "Запрос с другого сайта запрещён.");
                return httplib::Server::HandlerResponse::Handled;
            }
            if (protectedWrite && !req.body.empty()) {
                const auto contentType = req.get_header_value("Content-Type");
                if (contentType.substr(0, contentType.find(';')) != "application/json") {
                    sendError(res, 415, "UNSUPPORTED_MEDIA_TYPE", "Ожидается application/json.");
                    return httplib::Server::HandlerResponse::Handled;
                }
            }
            return httplib::Server::HandlerResponse::Unhandled;
        });

        svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr) {
            sendInternal(res);
        });
        svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
            const bool isApi = req.path.rfind("/api/", 0) == 0;
            if (isApi && res.body.empty()) {
                if (res.status == 404) sendNotFound(res, "Маршрут не найден.");
                else if (res.status == 405) sendError(res, 405, "VALIDATION_ERROR", "Метод не поддерживается.");
                else sendValidation(res, "Некорректный запрос.");
            }
        });

        // --- авторизация
        svr.Post("/api/auth/register", [this](const httplib::Request& r, httplib::Response& s) { handleRegister(r, s); });
        svr.Post("/api/auth/login", [this](const httplib::Request& r, httplib::Response& s) { handleLogin(r, s); });
        svr.Post("/api/auth/logout", [this](const httplib::Request& r, httplib::Response& s) { handleLogout(r, s); });
        svr.Get("/api/auth/me", [this](const httplib::Request& r, httplib::Response& s) { handleMe(r, s); });
        svr.Patch("/api/auth/me", [this](const httplib::Request& r, httplib::Response& s) { handleUpdateAccount(r, s); });
        svr.Put(R"(/api/admin/users/(\d+)/blocked)", [this](const auto& r, auto& s) { handleBlocked(r, s); });
        svr.Get("/api/admin/users", [this](const httplib::Request& r, httplib::Response& s) { handleAdminList(r, s); });
        svr.Put(R"(/api/admin/users/(\d+)/admin)", [this](const httplib::Request& r, httplib::Response& s) { handleGrantAdmin(r, s); });
        svr.Delete(R"(/api/admin/users/(\d+)/admin)", [this](const httplib::Request& r, httplib::Response& s) { handleRevokeAdmin(r, s); });

        svr.Get("/api/support", [this](const httplib::Request& r, httplib::Response& s) { handleSupportList(r, s); });
        svr.Post("/api/support", [this](const httplib::Request& r, httplib::Response& s) { handleSupportMessage(r, s, false); });
        svr.Put(R"(/api/support/(\d+)/reply)", [this](const httplib::Request& r, httplib::Response& s) { handleSupportMessage(r, s, true); });
        svr.Put(R"(/api/support/(\d+)/assignee)", [this](const httplib::Request& r, httplib::Response& s) { handleAssignee(r, s); });
        svr.Put(R"(/api/support/(\d+)/tag)", [this](const httplib::Request& r, httplib::Response& s) { handleTicketTag(r, s); });
        svr.Put(R"(/api/admin/users/(\d+)/support-tags)", [this](const httplib::Request& r, httplib::Response& s) { handleSupportTags(r, s); });
        svr.Put(R"(/api/admin/users/(\d+)/support)", [this](const httplib::Request& r, httplib::Response& s) { handleSupportSettings(r, s); });

        // --- задачи (специальные маршруты раньше маршрутов с id; id принимает только цифры)
        svr.Get("/api/analytics", [this](const auto& r, auto& s) { handleAnalytics(r, s); });
        svr.Put(R"(/api/admin/users/(\d+)/analytics)", [this](const auto& r, auto& s) { handleAnalyticsAccess(r, s); });
        svr.Get("/api/tasks/top", guarded(&App::handleTop));
        svr.Get("/api/tasks/statistics", guarded(&App::handleStatistics));
        svr.Get("/api/tasks/recommendations", guarded(&App::handleRecommendations));
        svr.Post("/api/tasks/order", guarded(&App::handleOrder));
        svr.Post("/api/tasks/import", guarded(&App::handleImport));
        svr.Get("/api/tasks", guarded(&App::handleList));
        svr.Post("/api/tasks", guarded(&App::handleCreate));
        svr.Get(R"(/api/tasks/(\d+))", guarded(&App::handleGetOne));
        svr.Put(R"(/api/tasks/(\d+))", guarded(&App::handleUpdate));
        svr.Delete(R"(/api/tasks/(\d+))", guarded(&App::handleDelete));
        svr.Patch(R"(/api/tasks/(\d+)/complete)", guarded(&App::handleComplete));

        // --- зависимости
        svr.Get("/api/dependencies", guarded(&App::handleDepsList));
        svr.Post("/api/dependencies/batch", guarded(&App::handleDepsBatch));
        svr.Post("/api/dependencies", guarded(&App::handleDepsAdd));
        svr.Delete("/api/dependencies", guarded(&App::handleDepsRemove));

        // --- документация и интерфейс
        if (fs::exists(cfg_.docsDir)) svr.set_mount_point("/docs", cfg_.docsDir);
        if (fs::exists(cfg_.webDir)) svr.set_mount_point("/", cfg_.webDir);
    }

private:
    Config cfg_;
    UserStore users_;
    int ownerId_ = 0;
    std::mutex adminRolesMutex_;
    std::mutex registrationMutex_;
    std::mutex workspacesMutex_;
    std::map<int, std::shared_ptr<UserWorkspace>> workspaces_;
    std::atomic<unsigned> importCounter_{0};

    using Handler = void (App::*)(const httplib::Request&, httplib::Response&, int userId, UserWorkspace& ws);

    std::string usersFile() const { return (fs::path(cfg_.dataDir) / "users.sqlite3").string(); }

    // Обёртка: проверка сессии (401), загрузка данных пользователя, блокировка его данных.
    std::function<void(const httplib::Request&, httplib::Response&)> guarded(Handler handler) {
        return [this, handler](const httplib::Request& req, httplib::Response& res) {
            int userId = 0;
            if (!authenticate(req, res, userId)) return;
            std::shared_ptr<UserWorkspace> ws = workspaceFor(userId, res);
            if (!ws) return;
            std::lock_guard<std::mutex> lock(ws->mutex);
            (this->*handler)(req, res, userId, *ws);
        };
    }

    static std::string sessionToken(const httplib::Request& req) {
        const std::string cookies = req.get_header_value("Cookie");
        const std::string key = std::string(SESSION_COOKIE) + "=";
        size_t pos = 0;
        while (pos < cookies.size()) {
            while (pos < cookies.size() && (cookies[pos] == ' ' || cookies[pos] == ';')) ++pos;
            size_t end = cookies.find(';', pos);
            if (end == std::string::npos) end = cookies.size();
            if (cookies.compare(pos, key.size(), key) == 0) return cookies.substr(pos + key.size(), end - pos - key.size());
            pos = end;
        }
        return "";
    }

    bool authenticate(const httplib::Request& req, httplib::Response& res, int& userId) {
        const std::string token = sessionToken(req);
        if (token.empty() || users_.authenticate(token, userId) != AuthStatus::Ok || users_.blocked(usersFile(), userId)) {
            sendError(res, 401, "UNAUTHORIZED", "Требуется вход в систему.");
            return false;
        }
        return true;
    }

    std::shared_ptr<UserWorkspace> workspaceFor(int userId, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(workspacesMutex_);
        auto it = workspaces_.find(userId);
        if (it != workspaces_.end()) return it->second;

        std::string error;
        if (!ensureUserDataDir(cfg_.dataDir, userId, error)) {
            std::cerr << "[error] " << error << "\n";
            sendInternal(res);
            return nullptr;
        }
        auto ws = std::make_shared<UserWorkspace>(cfg_.dataDir, userId);
        if (!ws->load(error)) {
            std::cerr << "[error] user " << userId << ": " << error << "\n";
            sendInternal(res);
            return nullptr;
        }
        workspaces_[userId] = ws;
        return ws;
    }

    // Сохранение с ответом 500 при ошибке.
    bool persistTasks(UserWorkspace& ws, httplib::Response& res) {
        std::string error;
        if (!ws.saveTasks(error)) {
            std::cerr << "[error] saveTasks: " << error << "\n";
            sendInternal(res);
            return false;
        }
        return true;
    }
    bool persistDeps(UserWorkspace& ws, httplib::Response& res) {
        std::string error;
        if (!ws.saveDependencies(error)) {
            std::cerr << "[error] saveDependencies: " << error << "\n";
            sendInternal(res);
            return false;
        }
        return true;
    }

    // ============================================================ авторизация

    static bool parseCredentials(const std::string& body, std::string& login, std::string& password) {
        json data = json::parse(body, nullptr, false);
        if (data.is_discarded() || !data.is_object()) return false;
        if (!data.contains("login") || !data["login"].is_string()) return false;
        if (!data.contains("password") || !data["password"].is_string()) return false;
        login = data["login"].get<std::string>();
        password = data["password"].get<std::string>();
        return true;
    }

    void handleRegister(const httplib::Request& req, httplib::Response& res) {
        std::string login, password;
        if (!parseCredentials(req.body, login, password)) {
            sendValidation(res, "Укажите логин и пароль.");
            return;
        }
        int userId = 0;
        std::string message;
        std::lock_guard<std::mutex> lock(registrationMutex_);
        AuthStatus st = users_.registerUser(login, password, userId, message);
        if (st == AuthStatus::InvalidInput) { sendValidation(res, message); return; }
        if (st == AuthStatus::LoginTaken) { sendError(res, 409, "LOGIN_TAKEN", message); return; }
        if (st != AuthStatus::Ok) { sendInternal(res); return; }

        std::string error;
        if (!users_.saveToDatabase(usersFile(), error)) {
            std::cerr << "[error] saveUsers: " << error << "\n";
            sendInternal(res);
            return;
        }
        sendJson(res, 201, {{"id", userId}, {"login", login}});
    }

    void handleLogin(const httplib::Request& req, httplib::Response& res) {
        std::string login, password;
        if (!parseCredentials(req.body, login, password)) {
            sendError(res, 401, "INVALID_CREDENTIALS", INVALID_CREDENTIALS_MESSAGE);
            return;
        }
        std::string token, message;
        int userId = 0;
        AuthStatus st = users_.login(login, password, token, userId, message);
        if (st != AuthStatus::Ok) {
            sendError(res, 401, "INVALID_CREDENTIALS", INVALID_CREDENTIALS_MESSAGE);
            return;
        }
        if (users_.blocked(usersFile(), userId)) {
            users_.logout(token);
            sendError(res, 403, "ACCOUNT_BLOCKED", "Аккаунт заблокирован.");
            return;
        }
        std::string storedLogin = login;
        users_.getLogin(userId, storedLogin);
        res.set_header("Set-Cookie", std::string(SESSION_COOKIE) + "=" + token +
                       "; HttpOnly; SameSite=Strict; Path=/; Max-Age=" + std::to_string(SESSION_MAX_AGE));
        sendJson(res, 200, {{"id", userId}, {"login", storedLogin}, {"role", roleFor(userId)}, {"analytics", canAnalytics(userId)}});
    }

    void handleLogout(const httplib::Request& req, httplib::Response& res) {
        const std::string token = sessionToken(req);
        if (!token.empty()) users_.logout(token);
        res.set_header("Set-Cookie", std::string(SESSION_COOKIE) + "=; HttpOnly; SameSite=Strict; Path=/; Max-Age=0");
        res.status = 204;
    }

    void handleMe(const httplib::Request& req, httplib::Response& res) {
        int userId = 0;
        if (!authenticate(req, res, userId)) return;
        std::string login;
        users_.getLogin(userId, login);
        sendJson(res, 200, {{"id", userId}, {"login", login}, {"role", roleFor(userId)}, {"analytics", canAnalytics(userId)}});
    }

    void handleUpdateAccount(const httplib::Request& req, httplib::Response& res) {
        int userId = 0;
        if (!authenticate(req, res, userId)) return;
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("currentPassword") || !data["currentPassword"].is_string() ||
            (!data.contains("login") && !data.contains("password")) ||
            (data.contains("login") && !data["login"].is_string()) ||
            (data.contains("password") && !data["password"].is_string())) {
            sendValidation(res, "Укажите текущий пароль и новый логин или пароль.");
            return;
        }
        const auto current = data["currentPassword"].get<std::string>();
        const auto login = data.value("login", std::string{});
        const auto password = data.value("password", std::string{});
        std::string message;
        const auto status = users_.updateCredentials(usersFile(), userId, current,
            data.contains("login") ? &login : nullptr, data.contains("password") ? &password : nullptr, message);
        if (status == AuthStatus::InvalidInput) { sendValidation(res, message); return; }
        if (status == AuthStatus::InvalidCredentials) { sendError(res, 403, "WRONG_PASSWORD", message); return; }
        if (status == AuthStatus::LoginTaken) { sendError(res, 409, "LOGIN_TAKEN", message); return; }
        if (status != AuthStatus::Ok) { sendInternal(res); return; }
        if (data.contains("password")) {
            res.set_header("Set-Cookie", std::string(SESSION_COOKIE) + "=; HttpOnly; SameSite=Strict; Path=/; Max-Age=0");
        }
        res.status = 204;
    }

    bool canAnalytics(int id) const { return id == ownerId_ || users_.analyticsAccess(usersFile(), id); }

    void handleAnalyticsAccess(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actor = 0;
        if (!authenticate(req, res, actor)) return;
        if (actor != ownerId_) { sendError(res, 403, "FORBIDDEN", "Owner access required."); return; }
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("enabled") || !data["enabled"].is_boolean()) {
            sendValidation(res, "Expected a boolean enabled field."); return;
        }
        const int id = pathId(req);
        if (id == ownerId_ || !users_.isAdmin(usersFile(), id)) { sendNotFound(res, "Administrator not found."); return; }
        users_.setAnalyticsAccess(usersFile(), id, data["enabled"].get<bool>());
        res.status = 204;
    }

    void handleAnalytics(const httplib::Request& req, httplib::Response& res) {
        int id = 0;
        if (!authenticate(req, res, id)) return;
        if (!canAnalytics(id)) { sendError(res, 403, "FORBIDDEN", "Analytics access required."); return; }
        const auto counts = users_.analyticsCounts(usersFile());
        int admins = 0;
        for (const auto& account : users_.listAccounts(usersFile())) if (account.admin && account.id != ownerId_) ++admins;
        const int owners = ownerId_ ? 1 : 0;
        json result = {{"accounts", {{"owner", owners}, {"admin", admins}, {"user", counts[0] - owners - admins}}},
                       {"tickets", {{"pending", counts[2]}, {"answered", counts[1] - counts[2]}}}};
        if (req.has_param("measure")) {
            std::vector<Task> sample;
            for (int i = 1; i <= 1000; ++i) {
                Task t; t.id = i; t.priority = (i * 7 % 5) + 1; sample.push_back(t);
            }
            auto measure = [&](auto operation) {
                std::vector<long long> times;
                for (int i = 0; i < 5; ++i) {
                    auto copy = sample;
                    const auto start = std::chrono::steady_clock::now();
                    operation(copy);
                    times.push_back(microsSince(start));
                }
                std::sort(times.begin(), times.end());
                return times[2];
            };
            result["sorting"] = {{"quick", measure([](auto& a){ quickSort(a, SortField::PRIORITY); })},
                                 {"merge", measure([](auto& a){ mergeSort(a, SortField::PRIORITY); })},
                                 {"insertion", measure([](auto& a){ insertionSort(a, SortField::PRIORITY); })}};
            result["top"] = {{"sort", measure([](auto& a){ getTopNByPriority(a, 10); })},
                             {"bst", measure([](auto& a){ TaskBST tree(TaskBST::KeyMode::ByPriority); tree.rebuild(a); tree.getTopNByPriority(10); })}};
        }
        sendJson(res, 200, result);
    }

    const char* roleFor(int userId) const {
        if (userId == ownerId_) return "owner";
        return users_.isAdmin(usersFile(), userId) ? "admin" : "user";
    }

    bool authorizeAdmin(const httplib::Request& req, httplib::Response& res) {
        int userId = 0;
        if (!authenticate(req, res, userId)) return false;
        if (userId == ownerId_ || users_.isAdmin(usersFile(), userId)) return true;
        sendError(res, 403, "FORBIDDEN", "Требуются права администратора.");
        return false;
    }

    static const std::vector<std::string>& ticketTags() {
        static const std::vector<std::string> tags{"account", "tasks", "bug", "other"};
        return tags;
    }

    static bool validTag(const json& tag) {
        if (!tag.is_string()) return false;
        for (const auto& allowed : ticketTags()) if (tag == allowed) return true;
        return false;
    }

    bool ticketStaff(const httplib::Request& req, httplib::Response& res, int& actor) {
        if (!authenticate(req, res, actor)) return false;
        if (actor == ownerId_ || users_.isAdmin(usersFile(), actor)) return true;
        sendError(res, 403, "FORBIDDEN", "Требуются права администратора.");
        return false;
    }

    void handleSupportTags(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actor = 0;
        if (!authenticate(req, res, actor)) return;
        if (actor != ownerId_) { sendError(res, 403, "FORBIDDEN", "Доступ к тегам назначает владелец."); return; }
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("tags") || !data["tags"].is_array() || data["tags"].size() > ticketTags().size()) {
            sendValidation(res, "Укажите список тегов."); return;
        }
        for (const auto& tag : data["tags"]) if (!validTag(tag)) { sendValidation(res, "Неизвестный тег."); return; }
        if (pathId(req) == ownerId_ || !users_.setSupportTags(usersFile(), actor, pathId(req), data["tags"].get<std::vector<std::string>>())) {
            sendNotFound(res, "Администратор не найден."); return;
        }
        res.status = 204;
    }

    void handleAssignee(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actor = 0;
        if (!authenticate(req, res, actor)) return;
        if (actor != ownerId_) { sendError(res, 403, "FORBIDDEN", "Ответственного назначает владелец."); return; }
        const auto data = json::parse(req.body, nullptr, false);
        int admin = 0;
        if (!data.is_object() || !data.contains("adminId") || !data["adminId"].is_number_integer() ||
            !parseInt(data["adminId"].dump(), admin)) {
            sendValidation(res, "Укажите ID администратора или 0, чтобы снять назначение."); return;
        }
        if (!users_.assignTicket(usersFile(), pathId(req), actor, admin)) {
            sendNotFound(res, "Обращение не найдено или у администратора нет доступа к категории."); return;
        }
        res.status = 204;
    }

    void handleTicketTag(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actor = 0;
        if (!ticketStaff(req, res, actor)) return;
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("tag") || !validTag(data["tag"])) {
            sendValidation(res, "Выберите категорию обращения."); return;
        }
        if (!users_.changeTicket(usersFile(), pathId(req), actor, actor == ownerId_, true, data["tag"].get<std::string>())) {
            sendNotFound(res, "Обращение или папка недоступны."); return;
        }
        res.status = 204;
    }

    void handleSupportList(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int id = 0;
        if (!authenticate(req, res, id)) return;
        const bool staff = id == ownerId_ || users_.isAdmin(usersFile(), id);
        const bool notify = id == ownerId_ || (staff && users_.supportNotifications(usersFile(), id));
        const int scopedAdmin = staff && id != ownerId_ ? id : 0;
        const int pending = notify ? users_.pendingTickets(usersFile(), scopedAdmin) : 0;
        if (req.has_param("count")) {
            sendJson(res, 200, {{"pending", pending}});
            return;
        }
        auto tickets = json::array();
        for (const auto& ticket : users_.listTickets(usersFile(), staff ? 0 : id, scopedAdmin)) {
            tickets.push_back({{"id", ticket.id}, {"login", ticket.login}, {"text", ticket.text}, {"reply", ticket.reply}, {"tag", ticket.tag}});
            if (staff) {
                tickets.back()["assignedTo"] = ticket.assignedTo;
                tickets.back()["assignee"] = ticket.assignee;
            }
        }
        json body = {{"tickets", tickets}, {"staff", staff}, {"pending", pending},
                     {"tags", scopedAdmin ? users_.supportTags(usersFile(), scopedAdmin) : ticketTags()}};
        if (id == ownerId_) {
            body["assignees"] = json::array();
            for (const auto& account : users_.listAccounts(usersFile())) {
                if (account.admin) body["assignees"].push_back({{"id", account.id}, {"login", account.login}, {"tags", users_.supportTags(usersFile(), account.id)}});
            }
            body["audit"] = json::array();
            for (const auto& entry : users_.supportAudit(usersFile())) {
                body["audit"].push_back({{"actor", entry.actor}, {"action", entry.action}, {"ticketId", entry.ticketId}, {"at", entry.at}});
            }
        }
        sendJson(res, 200, body);
    }

    void handleSupportMessage(const httplib::Request& req, httplib::Response& res, bool reply) {
        int id = 0;
        if (reply ? !authorizeAdmin(req, res) : !authenticate(req, res, id)) return;
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("text") || !data["text"].is_string()) {
            sendValidation(res, "Введите текст сообщения.");
            return;
        }
        const auto text = data["text"].get<std::string>();
        if (text.size() > 8000 || text.find('\0') != std::string::npos || text.find_first_not_of(" \t\r\n") == std::string::npos) {
            sendValidation(res, "Сообщение пустое или слишком длинное.");
            return;
        }
        if (!reply) {
            if (!data.contains("tag") || !validTag(data["tag"])) {
                sendValidation(res, "Выберите категорию обращения."); return;
            }
            users_.createTicket(usersFile(), id, text, data["tag"].get<std::string>());
            res.status = 201;
        } else {
            std::lock_guard<std::mutex> lock(adminRolesMutex_);
            int actor = 0;
            if (!ticketStaff(req, res, actor)) return;
            if (users_.changeTicket(usersFile(), pathId(req), actor, actor == ownerId_, false, text)) res.status = 204;
            else sendNotFound(res, "Обращение недоступно или на него уже ответили.");
        }
    }

    void handleSupportSettings(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actor = 0;
        if (!authenticate(req, res, actor)) return;
        if (actor != ownerId_) {
            sendError(res, 403, "FORBIDDEN", "Получателей уведомлений выбирает владелец.");
            return;
        }
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("enabled") || !data["enabled"].is_boolean()) {
            sendValidation(res, "Укажите enabled (true или false).");
            return;
        }
        if (!users_.setSupportNotifications(usersFile(), pathId(req), data["enabled"].get<bool>())) {
            sendNotFound(res, "Администратор не найден.");
            return;
        }
        res.status = 204;
    }

    void handleBlocked(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actor = 0;
        if (!authenticate(req, res, actor)) return;
        const int id = pathId(req);
        if (id == ownerId_ || actor == id || (actor != ownerId_ &&
            (!users_.isAdmin(usersFile(), actor) || users_.isAdmin(usersFile(), id)))) {
            sendError(res, 403, "FORBIDDEN", "Недостаточно прав для изменения блокировки."); return;
        }
        std::string login;
        if (!users_.getLogin(id, login)) { sendNotFound(res, "Пользователь не найден."); return; }
        const auto data = json::parse(req.body, nullptr, false);
        if (!data.is_object() || !data.contains("blocked") || !data["blocked"].is_boolean()) {
            sendValidation(res, "Укажите статус блокировки."); return;
        }
        if (data.contains("comment") && !data["comment"].is_string()) {
            sendValidation(res, "Комментарий должен быть строкой."); return;
        }
        const auto comment = data.value("comment", std::string{});
        if (comment.size() > 2000 || comment.find('\0') != std::string::npos) {
            sendValidation(res, "Комментарий слишком длинный или содержит недопустимый символ."); return;
        }
        users_.setBlocked(usersFile(), id, data["blocked"].get<bool>(), comment);
        res.status = 204;
    }

    void handleAdminList(const httplib::Request& req, httplib::Response& res) {
        int actor = 0;
        if (!authenticate(req, res, actor)) return;
        const bool sessionIsOwner = actor == ownerId_;
        if (!sessionIsOwner && !users_.isAdmin(usersFile(), actor)) {
            sendError(res, 403, "FORBIDDEN", "Требуются права администратора.");
            return;
        }
        auto accounts = json::array();
        for (const auto& account : users_.listAccounts(usersFile())) {
            accounts.push_back({{"id", account.id}, {"login", account.login},
                                {"role", account.id == ownerId_ ? "owner" : account.admin ? "admin" : "user"}});
            accounts.back()["blocked"] = users_.blocked(usersFile(), account.id);
            if (accounts.back()["blocked"] == true && (sessionIsOwner || !account.admin)) {
                accounts.back()["blockComment"] = users_.blockComment(usersFile(), account.id);
            }
            if (sessionIsOwner) {
                accounts.back()["analytics"] = account.admin && users_.analyticsAccess(usersFile(), account.id);
                accounts.back()["supportNotifications"] = account.supportNotifications;
                accounts.back()["supportTags"] = account.admin ? users_.supportTags(usersFile(), account.id) : std::vector<std::string>{};
            }
        }
        sendJson(res, 200, {{"users", accounts}});
    }

    void handleRevokeAdmin(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        int actorId = 0;
        if (!authenticate(req, res, actorId)) return;
        if (actorId != ownerId_) {
            sendError(res, 403, "FORBIDDEN", "Снимать права администратора может только владелец.");
            return;
        }
        const int id = pathId(req);
        if (id == 0) { sendValidation(res, "Некорректный ID пользователя."); return; }
        if (id == ownerId_) {
            sendError(res, 409, "OWNER_ROLE", "Роль владельца изменить нельзя.");
            return;
        }
        if (!users_.revokeAdmin(usersFile(), id)) {
            sendNotFound(res, "Пользователь не найден.");
            return;
        }
        res.status = 204;
    }

    void handleGrantAdmin(const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(adminRolesMutex_);
        if (!authorizeAdmin(req, res)) return;
        const int id = pathId(req);
        if (id == 0) { sendValidation(res, "Некорректный ID пользователя."); return; }
        if (id == ownerId_) {
            sendError(res, 409, "OWNER_ROLE", "Роль владельца изменить нельзя.");
            return;
        }
        if (!users_.grantAdmin(usersFile(), id)) {
            sendNotFound(res, "Пользователь не найден.");
            return;
        }
        res.status = 204;
    }

    // ============================================================ задачи: CRUD

    static int pathId(const httplib::Request& req) {
        int id = 0;
        parseInt(req.matches[1].str(), id);
        return id;
    }

    void handleCreate(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        Task task;
        std::string error;
        if (!parseTaskBody(req.body, task, false, error)) { sendValidation(res, error); return; }
        task.id = generateNextId(ws.tasks);
        if (task.id == 0) { sendValidation(res, "Не удалось назначить ID: числа исчерпаны."); return; }
        if (!addTask(ws.tasks, task, error)) { sendValidation(res, error); return; }
        ws.graph.addTask(task.id);
        if (!persistTasks(ws, res)) return;
        res.set_header("Location", "/api/tasks/" + std::to_string(task.id));
        sendJson(res, 201, taskToJson(task));
    }

    void handleGetOne(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        const int id = pathId(req);
        Task* t = ws.findTask(id);
        if (!t) { sendNotFound(res, "Задача с ID " + std::to_string(id) + " не найдена."); return; }
        sendJson(res, 200, taskToJson(*t));
    }

    void handleUpdate(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        const int id = pathId(req);
        Task* existing = ws.findTask(id);
        if (!existing) { sendNotFound(res, "Задача с ID " + std::to_string(id) + " не найдена."); return; }

        Task updated = *existing;
        std::string error;
        if (!parseTaskBody(req.body, updated, true, error)) { sendValidation(res, error); return; }
        updated.id = id;
        if (!updateTask(ws.tasks, id, updated, error)) { sendValidation(res, error); return; }
        if (!persistTasks(ws, res)) return;
        sendJson(res, 200, taskToJson(updated));
    }

    void handleDelete(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        const int id = pathId(req);
        if (!ws.findTask(id)) { sendNotFound(res, "Задача с ID " + std::to_string(id) + " не найдена."); return; }
        if (ws.graph.hasDependencies(id)) {
            sendError(res, 409, "HAS_DEPENDENCIES", "Задача связана с другими задачами. Сначала удалите связи.");
            return;
        }
        std::string error;
        if (!deleteTask(ws.tasks, id, error)) { sendInternal(res); return; }
        ws.graph.removeTask(id);
        if (!persistTasks(ws, res)) return;
        sendJson(res, 200, {{"message", "Задача удалена"}});
    }

    void handleComplete(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        const int id = pathId(req);
        Task* t = ws.findTask(id);
        if (!t) { sendNotFound(res, "Задача с ID " + std::to_string(id) + " не найдена."); return; }
        t->status = true;
        if (!persistTasks(ws, res)) return;
        sendJson(res, 200, taskToJson(*t));
    }

    // ============================================================ поиск, фильтры, сортировка

    // Значение query-параметра; has = передан ли он.
    static bool param(const httplib::Request& req, const std::string& name, std::string& value) {
        if (!req.has_param(name)) return false;
        value = req.get_param_value(name);
        return true;
    }

    static bool priorityParam(const httplib::Request& req, const std::string& name, int& out, bool& present,
                              std::string& error) {
        present = false;
        std::string v;
        if (!param(req, name, v)) return true;
        int n = 0;
        if (!parseInt(v, n) || n < 1 || n > 5) {
            error = "Параметр " + name + " должен быть целым числом от 1 до 5.";
            return false;
        }
        out = n;
        present = true;
        return true;
    }

    void handleList(const httplib::Request& req, httplib::Response& res, int userId, UserWorkspace& ws) {
        std::string error, v;
        TaskFilters filters;
        bool overdue = false, dueToday = false;

        if (param(req, "status", v)) {
            bool b = false;
            if (!parseBool(v, b)) { sendValidation(res, "Параметр status должен быть true или false."); return; }
            filters.useStatus = true;
            filters.status = b;
        }

        int p = 0, pmin = 0, pmax = 0;
        bool hasP = false, hasMin = false, hasMax = false;
        if (!priorityParam(req, "priority", p, hasP, error) || !priorityParam(req, "priorityMin", pmin, hasMin, error) ||
            !priorityParam(req, "priorityMax", pmax, hasMax, error)) {
            sendValidation(res, error);
            return;
        }
        if (hasP) {
            filters.usePriority = true;
            filters.minPriority = filters.maxPriority = p;
        } else if (hasMin || hasMax) {
            filters.usePriority = true;
            filters.minPriority = hasMin ? pmin : 1;
            filters.maxPriority = hasMax ? pmax : 5;
            if (filters.minPriority > filters.maxPriority) {
                sendValidation(res, "priorityMin не может быть больше priorityMax.");
                return;
            }
        }

        std::string from, to;
        const bool hasFrom = param(req, "deadlineFrom", from);
        const bool hasTo = param(req, "deadlineTo", to);
        if ((hasFrom && !isValidDate(from)) || (hasTo && !isValidDate(to))) {
            sendValidation(res, "Даты deadlineFrom и deadlineTo должны быть в формате YYYY-MM-DD.");
            return;
        }
        if (hasFrom || hasTo) {
            filters.useDeadlineRange = true;
            filters.deadlineFrom = hasFrom ? from : "0001-01-01";
            filters.deadlineTo = hasTo ? to : "9999-12-31";
            if (filters.deadlineFrom > filters.deadlineTo) {
                sendValidation(res, "deadlineFrom не может быть позже deadlineTo.");
                return;
            }
        }

        if (param(req, "overdue", v) && !parseBool(v, overdue)) { sendValidation(res, "Параметр overdue должен быть true или false."); return; }
        if (param(req, "dueToday", v) && !parseBool(v, dueToday)) { sendValidation(res, "Параметр dueToday должен быть true или false."); return; }

        if (req.has_param("tags")) {
            auto range = req.params.equal_range("tags");
            for (auto it = range.first; it != range.second; ++it) {
                if (!it->second.empty()) filters.tags.push_back(it->second);
            }
            filters.useTags = !filters.tags.empty();
        }
        if (param(req, "tagMatch", v)) {
            if (v != "all" && v != "any") { sendValidation(res, "Параметр tagMatch должен быть all или any."); return; }
            filters.matchAllTags = (v == "all");
        }

        const bool customSort = userId == ownerId_ || users_.isAdmin(usersFile(), userId);
        std::string searchText, searchAlgorithm = "linear";
        param(req, "search", searchText);
        if (customSort && param(req, "searchAlgorithm", v)) {
            if (v != "linear" && v != "binary") { sendValidation(res, "Параметр searchAlgorithm должен быть linear или binary."); return; }
            searchAlgorithm = v;
        }

        SortField field = customSort ? SortField::ID : SortField::DEADLINE;
        if (param(req, "sortBy", v)) {
            if (v == "id") field = SortField::ID;
            else if (v == "priority") field = SortField::PRIORITY;
            else if (v == "deadline") field = SortField::DEADLINE;
            else if (v == "name") field = SortField::NAME;
            else { sendValidation(res, "Параметр sortBy должен быть id, priority, deadline или name."); return; }
        }
        SortOrder order = SortOrder::ASC;
        if (param(req, "sortOrder", v)) {
            if (v == "asc") order = SortOrder::ASC;
            else if (v == "desc") order = SortOrder::DESC;
            else { sendValidation(res, "Параметр sortOrder должен быть asc или desc."); return; }
        }
        std::string sortAlgorithm = customSort ? "quick" : "merge";
        if (customSort && param(req, "sortAlgorithm", v)) {
            if (v != "quick" && v != "insertion" && v != "merge") {
                sendValidation(res, "Параметр sortAlgorithm должен быть quick, insertion или merge.");
                return;
            }
            sortAlgorithm = v;
        }

        const auto start = std::chrono::steady_clock::now();
        const std::string today = todayString();

        // 1. Фильтры
        std::vector<Task> result = filterTasks(ws.tasks, filters);
        if (overdue) result = filterOverdue(result, today);
        if (dueToday) result = filterDueToday(result, today);

        // 2. Поиск
        if (!searchText.empty()) {
            if (searchAlgorithm == "linear") {
                result = searchTasksByName(result, searchText);
            } else {
                // Бинарному поиску нужен список, отсортированный по названию.
                std::vector<Task> byName = result;
                mergeSort(byName, SortField::NAME, SortOrder::ASC);
                const int idx = binarySearchByName(byName, searchText);
                result.clear();
                if (idx >= 0) result.push_back(byName[static_cast<size_t>(idx)]);
            }
        }

        // 3. Сортировка (без sortBy — по возрастанию ID)
        if (sortAlgorithm == "quick") quickSort(result, field, order);
        else if (sortAlgorithm == "insertion") insertionSort(result, field, order);
        else mergeSort(result, field, order);

        res.set_header("X-Elapsed-Microseconds", std::to_string(microsSince(start)));
        sendJson(res, 200, tasksToJson(result));
    }

    void handleTop(const httplib::Request& req, httplib::Response& res, int userId, UserWorkspace& ws) {
        int n = 0;
        if (!req.has_param("n") || !parseInt(req.get_param_value("n"), n) || n < 1) {
            sendValidation(res, "Параметр n обязателен и должен быть целым числом не меньше 1.");
            return;
        }
        std::string method = "sort";
        if ((userId == ownerId_ || users_.isAdmin(usersFile(), userId)) && req.has_param("method")) method = req.get_param_value("method");
        if (method != "sort" && method != "bst") {
            sendValidation(res, "Параметр method должен быть sort или bst.");
            return;
        }

        const auto start = std::chrono::steady_clock::now();
        std::vector<Task> top;
        if (method == "sort") {
            top = getTopNByPriority(ws.tasks, n);
        } else {
            TaskBST bst(TaskBST::KeyMode::ByPriority);
            bst.rebuild(ws.tasks);
            top = bst.getTopNByPriority(n);
        }
        res.set_header("X-Elapsed-Microseconds", std::to_string(microsSince(start)));
        sendJson(res, 200, tasksToJson(top));
    }

    void handleStatistics(const httplib::Request&, httplib::Response& res, int, UserWorkspace& ws) {
        const TaskStatistics s = calculateStatistics(ws.tasks, todayString());
        json dist = json::object();
        for (int i = 0; i < 5; ++i) dist[std::to_string(i + 1)] = s.priorityDistribution[static_cast<size_t>(i)];
        sendJson(res, 200, {{"total", s.totalTasks}, {"completed", s.completedTasks},
                            {"uncompleted", s.pendingTasks}, {"priorityDistribution", dist},
                            {"overdueTasks", s.overdueTasks}, {"completionPercentage", s.completionPercentage}});
    }

    // ============================================================ импорт

    void handleImport(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        const std::string format = req.has_param("format") ? req.get_param_value("format") : "";
        if (format != "csv" && format != "json") {
            sendValidation(res, "Параметр format обязателен и должен быть csv или json.");
            return;
        }
        std::string mode = "append";
        if (req.has_param("mode")) mode = req.get_param_value("mode");
        if (mode != "append" && mode != "replace") {
            sendValidation(res, "Параметр mode должен быть append или replace.");
            return;
        }
        if (!req.has_file("file")) {
            sendValidation(res, "Передайте файл в поле file (multipart/form-data).");
            return;
        }
        const auto file = req.get_file_value("file");

        // Файл парсится модулем storage, поэтому сначала кладём его во временный файл.
        const std::string tmpPath = (fs::path(cfg_.dataDir) /
            ("import_" + std::to_string(importCounter_.fetch_add(1)) + "." + format)).string();
        {
            std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
            if (!out) { sendInternal(res); return; }
            out.write(file.content.data(), static_cast<std::streamsize>(file.content.size()));
        }

        std::vector<Task> imported;
        std::string error;
        const bool ok = (format == "csv") ? loadTasksFromCSV(tmpPath, imported, error)
                                          : loadTasksFromJSON(tmpPath, imported, error);
        std::error_code ec;
        fs::remove(tmpPath, ec);

        if (!ok || !validateTasks(imported, error)) {
            // Ничего не добавляем: импорт атомарный.
            sendValidation(res, error.empty() ? "Файл не удалось разобрать." : error);
            return;
        }

        if (mode == "append") {
            for (const Task& t : imported) {
                if (ws.findTask(t.id)) {
                    sendError(res, 409, "IMPORT_CONFLICT", "Задача с ID " + std::to_string(t.id) +
                              " уже существует. Используйте режим replace или измените ID.");
                    return;
                }
            }
            for (const Task& t : imported) {
                ws.tasks.push_back(t);
                ws.graph.addTask(t.id);
            }
            if (!persistTasks(ws, res)) return;
        } else {
            ws.tasks = imported;
            ws.resetGraph();                       // старые зависимости относились к прежним задачам
            if (!persistTasks(ws, res) || !persistDeps(ws, res)) return;
        }
        sendJson(res, 200, {{"imported", static_cast<int>(imported.size())}});
    }

    // ============================================================ зависимости

    void handleDepsList(const httplib::Request&, httplib::Response& res, int, UserWorkspace& ws) {
        json list = json::array();
        for (const Task& t : ws.tasks) {
            for (int dependent : ws.graph.getSuccessors(t.id)) {
                list.push_back({{"taskId", dependent}, {"dependsOn", t.id}});
            }
        }
        sendJson(res, 200, list);
    }

    static bool parseDependencyBody(const std::string& body, int& taskId, int& dependsOn, std::string& error) {
        json data = json::parse(body, nullptr, false);
        if (data.is_discarded() || !data.is_object() || !data.contains("taskId") || !data.contains("dependsOn") ||
            !data["taskId"].is_number_integer() || !data["dependsOn"].is_number_integer()) {
            error = "Укажите целые числа taskId и dependsOn.";
            return false;
        }
        const long long a = data["taskId"].get<long long>();
        const long long b = data["dependsOn"].get<long long>();
        if (a < 1 || b < 1 || a > 2147483647LL || b > 2147483647LL) {
            error = "taskId и dependsOn должны быть положительными целыми числами.";
            return false;
        }
        taskId = static_cast<int>(a);
        dependsOn = static_cast<int>(b);
        return true;
    }

    void handleDepsBatch(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        const auto body = json::parse(req.body, nullptr, false);
        if (!body.is_array() || body.empty() || body.size() > 500) {
            sendValidation(res, "Select between 1 and 500 dependencies."); return;
        }
        auto candidate = ws.graph;
        int added = 0;
        for (const auto& edge : body) {
            int task = 0, prerequisite = 0;
            std::string error;
            if (!parseDependencyBody(edge.dump(), task, prerequisite, error)) { sendValidation(res, error); return; }
            if (task == prerequisite) { sendValidation(res, "A task cannot depend on itself."); return; }
            if (!ws.findTask(task) || !ws.findTask(prerequisite)) { sendNotFound(res, "Task not found."); return; }
            const auto successors = candidate.getSuccessors(prerequisite);
            if (std::find(successors.begin(), successors.end(), task) != successors.end()) continue;
            if (!candidate.addDependency(prerequisite, task, error)) {
                sendError(res, 409, "DEPENDENCY_CYCLE", "Dependencies would create a cycle."); return;
            }
            ++added;
        }
        std::swap(ws.graph, candidate);
        if (!persistDeps(ws, res)) { std::swap(ws.graph, candidate); return; }
        sendJson(res, 201, {{"added", added}});
    }

    void handleDepsAdd(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        int taskId = 0, dependsOn = 0;
        std::string error;
        if (!parseDependencyBody(req.body, taskId, dependsOn, error)) { sendValidation(res, error); return; }
        if (taskId == dependsOn) { sendValidation(res, "Задача не может зависеть от самой себя."); return; }
        for (int id : {taskId, dependsOn}) {
            if (!ws.findTask(id)) { sendNotFound(res, "Задача с ID " + std::to_string(id) + " не найдена."); return; }
        }
        for (int dependent : ws.graph.getSuccessors(dependsOn)) {
            if (dependent == taskId) {
                sendError(res, 409, "DEPENDENCY_EXISTS", "Такая зависимость уже существует.");
                return;
            }
        }
        // Ребро идёт от предпосылки (dependsOn) к зависимой задаче (taskId); цикл ищется поиском в глубину.
        if (!ws.graph.addDependency(dependsOn, taskId, error)) {
            sendError(res, 409, "DEPENDENCY_CYCLE", "Зависимость создаёт цикл.");
            return;
        }
        if (!persistDeps(ws, res)) return;
        sendJson(res, 201, {{"taskId", taskId}, {"dependsOn", dependsOn}});
    }

    void handleDepsRemove(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        int taskId = 0, dependsOn = 0;
        if (!req.has_param("taskId") || !req.has_param("dependsOn") ||
            !parseInt(req.get_param_value("taskId"), taskId) || !parseInt(req.get_param_value("dependsOn"), dependsOn) ||
            taskId < 1 || dependsOn < 1) {
            sendValidation(res, "Укажите положительные целые параметры taskId и dependsOn.");
            return;
        }
        std::string error;
        if (!ws.graph.removeDependency(dependsOn, taskId, error)) {
            sendNotFound(res, "Зависимость не найдена.");
            return;
        }
        if (!persistDeps(ws, res)) return;
        sendJson(res, 200, {{"message", "Зависимость удалена"}});
    }

    // Рекомендованный порядок всех невыполненных задач (id в порядке выполнения).
    bool recommended(UserWorkspace& ws, std::vector<Task>& ordered, httplib::Response& res) {
        std::vector<int> ids;
        std::string error;
        if (!ws.graph.recommendedOrder(ws.tasks, ids, error)) {
            std::cerr << "[error] recommendedOrder: " << error << "\n";
            sendInternal(res);
            return false;
        }
        ordered.clear();
        for (int id : ids) {
            if (Task* t = ws.findTask(id)) ordered.push_back(*t);
        }
        return true;
    }

    void handleRecommendations(const httplib::Request&, httplib::Response& res, int, UserWorkspace& ws) {
        std::vector<Task> ordered;
        if (!recommended(ws, ordered, res)) return;
        sendJson(res, 200, tasksToJson(ordered));
    }

    // Порядок выполнения выбранных задач (до 5): берётся из общего рекомендованного порядка.
    void handleOrder(const httplib::Request& req, httplib::Response& res, int, UserWorkspace& ws) {
        json data = json::parse(req.body, nullptr, false);
        if (data.is_discarded() || !data.is_object() || !data.contains("ids") || !data["ids"].is_array()) {
            sendValidation(res, "Укажите массив ids.");
            return;
        }
        std::vector<int> chosen;
        for (const auto& item : data["ids"]) {
            if (!item.is_number_integer() || item.get<long long>() < 1 || item.get<long long>() > 2147483647LL) {
                sendValidation(res, "ids должен содержать положительные целые числа.");
                return;
            }
            const int id = item.get<int>();
            for (int c : chosen) {
                if (c == id) { sendValidation(res, "ID в списке не должны повторяться."); return; }
            }
            chosen.push_back(id);
        }
        if (chosen.empty() || chosen.size() > 5) {
            sendValidation(res, "Выберите от 1 до 5 задач.");
            return;
        }
        for (int id : chosen) {
            if (!ws.findTask(id)) { sendNotFound(res, "Задача с ID " + std::to_string(id) + " не найдена."); return; }
        }
        std::vector<Task> ordered;
        if (!recommended(ws, ordered, res)) return;
        std::vector<Task> result;
        for (const Task& t : ordered) {
            for (int c : chosen) {
                if (c == t.id) { result.push_back(t); break; }
            }
        }
        sendJson(res, 200, tasksToJson(result));
    }
};

// ------------------------------------------------------------------ запуск

bool parseArgs(int argc, char** argv, Config& cfg, std::string& error) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](std::string& out) {
            if (i + 1 >= argc) { error = "Для " + a + " нужно значение."; return false; }
            out = argv[++i];
            return true;
        };
        std::string v;
        if (a == "--port") {
            if (!next(v)) return false;
            int p = 0;
            if (!parseInt(v, p) || p < 1 || p > 65535) { error = "Некорректный порт: " + v; return false; }
            cfg.port = p;
        } else if (a == "--host") { if (!next(cfg.host)) return false; }
        else if (a == "--data") { if (!next(cfg.dataDir)) return false; }
        else if (a == "--web") { if (!next(cfg.webDir)) return false; }
        else if (a == "--docs") { if (!next(cfg.docsDir)) return false; }
        else { error = "Неизвестный параметр: " + a; return false; }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Config cfg;
    std::string error;
    if (!parseArgs(argc, argv, cfg, error)) {
        std::cerr << error << "\nИспользование: task_server [--port 8080] [--host 0.0.0.0] "
                             "[--data data] [--web frontend] [--docs docs]\n";
        return 2;
    }

    App app(cfg);
    if (!app.init(error)) {
        std::cerr << "Ошибка запуска: " << error << "\n";
        return 1;
    }

    httplib::Server svr;
    app.registerRoutes(svr);

    std::cout << "Velnora: http://localhost:" << cfg.port << "  (данные: " << cfg.dataDir << ")\n";
    if (!svr.listen(cfg.host, cfg.port)) {
        std::cerr << "Не удалось запустить сервер на " << cfg.host << ":" << cfg.port
                  << " (порт занят?)\n";
        return 1;
    }
    return 0;
}
