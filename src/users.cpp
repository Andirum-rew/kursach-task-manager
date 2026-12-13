#include "users.h"

#include "crypto.h"
#include "text_utils.h"

#include <nlohmann/json.hpp>
#include <sqlite3.h>
#include <memory>
#include <sstream>
#include <stdexcept>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <utility>

using json = nlohmann::json;
namespace fs = std::filesystem;

const char* const INVALID_CREDENTIALS_MESSAGE = "Неверный логин или пароль";

namespace {

const std::size_t SALT_BYTES = 16;
const std::size_t HASH_BYTES = 32;
const std::size_t TOKEN_BYTES = 32;

// Число символов UTF-8 (байты продолжения 10xxxxxx не считаются).
std::size_t countCharacters(const std::string& text) {
    std::size_t count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

bool isLoginCharacter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
}

bool isAlphanumeric(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

bool isHex(const std::string& text, std::size_t expectedLength) {
    if (text.size() != expectedLength) return false;
    std::string bytes;
    return fromHex(text, bytes);
}

} // namespace

// --------------------------------------------------
// Проверка логина и пароля
// --------------------------------------------------

static bool validateLoginFormat(const std::string& login, std::string& error) {
    const std::size_t length = login.size();

    if (length < 3 || length > 32) {
        error = "Логин должен содержать от 3 до 32 символов.";
        return false;
    }

    for (char c : login) {
        if (!isLoginCharacter(c)) {
            error = "Логин может содержать только латинские буквы, цифры и символы _ . -";
            return false;
        }
    }

    if (!isAlphanumeric(login.front())) { error = "Логин должен начинаться с буквы или цифры."; return false; }
    error.clear();
    return true;
}

bool validateLogin(const std::string& login, std::string& error) {
    if (!validateLoginFormat(login, error)) return false;
    std::string normalized;
    for (unsigned char c : login) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c == '0') c = 'o';
        if (c == '1') c = 'i';
        if (c == '3') c = 'e';
        if (c == '4') c = 'a';
        if (c == '5') c = 's';
        if (c >= 'a' && c <= 'z') normalized += static_cast<char>(c);
    }
    for (const std::string word : {"fuck", "shit", "bitch", "cunt", "blyat", "blyad", "suka", "huy", "hui", "khuy", "khui", "pizd", "yeban", "eblan"}) {
        if (normalized.find(word) != std::string::npos) {
            error = "Логин содержит недопустимое выражение.";
            return false;
        }
    }
    if (!isAlphanumeric(login.front())) {
        error = "Логин должен начинаться с буквы или цифры.";
        return false;
    }

    error.clear();
    return true;
}

bool validatePassword(const std::string& password, std::string& error) {
    const std::size_t length = countCharacters(password);

    if (length < 8 || length > 32) {
        error = "Пароль должен содержать от 8 до 32 символов.";
        return false;
    }

    for (unsigned char c : password) {
        if (c < 0x20 || c == 0x7F) {
            error = "Пароль содержит недопустимые символы.";
            return false;
        }
    }

    error.clear();
    return true;
}

// --------------------------------------------------
// UserStore
// --------------------------------------------------

UserStore::UserStore(int iterations, long long sessionTtlSeconds,
                     std::function<long long()> clock)
    : iterations_(iterations < 1 ? 1 : iterations),
      sessionTtl_(sessionTtlSeconds),
      clock_(std::move(clock)) {}

long long UserStore::now() const {
    if (clock_) return clock_();

    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string UserStore::hashPassword(const std::string& password,
                                    const std::string& saltHex, int iterations) const {
    std::string salt;
    fromHex(saltHex, salt);
    return toHex(pbkdf2HmacSha256(password, salt, iterations, HASH_BYTES));
}

void UserStore::removeExpiredSessions(long long currentTime) {
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        if (currentTime >= it->second.expiresAt) {
            it = sessions_.erase(it);
        }
        else {
            ++it;
        }
    }
}

AuthStatus UserStore::registerUser(const std::string& login, const std::string& password,
                                   int& userId, std::string& message) {
    userId = 0;

    if (!validateLogin(login, message) || !validatePassword(password, message)) {
        return AuthStatus::InvalidInput;
    }

    if (equalsNoCase(login, password)) {
        message = "Пароль не должен совпадать с логином.";
        return AuthStatus::InvalidInput;
    }

    // Хеширование выполняется вне блокировки: оно намеренно медленное.
    User user;
    user.login = login;
    user.salt = randomHex(SALT_BYTES);
    user.iterations = iterations_;
    user.passwordHash = hashPassword(password, user.salt, user.iterations);

    std::lock_guard<std::mutex> lock(mutex_);

    for (const User& existing : users_) {
        if (equalsNoCase(existing.login, login)) {
            message = "Пользователь с таким логином уже существует.";
            return AuthStatus::LoginTaken;
        }
    }

    user.id = nextId_++;
    users_.push_back(user);

    userId = user.id;
    message.clear();
    return AuthStatus::Ok;
}

AuthStatus UserStore::login(const std::string& login, const std::string& password,
                            std::string& token, int& userId, std::string& message) {
    token.clear();
    userId = 0;
    message = INVALID_CREDENTIALS_MESSAGE;

    User found;
    bool exists = false;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        for (const User& user : users_) {
            if (equalsNoCase(user.login, login)) {
                found = user;
                exists = true;
                break;
            }
        }
    }

    // Для несуществующего логина считаем хеш так же долго, как для существующего:
    // по времени ответа нельзя понять, есть ли такой логин.
    std::string expectedHash = exists ? found.passwordHash : std::string(HASH_BYTES * 2, '0');
    std::string actualHash = exists
        ? hashPassword(password, found.salt, found.iterations)
        : hashPassword(password, std::string(SALT_BYTES * 2, '0'), iterations_);

    if (!exists || !constantTimeEquals(expectedHash, actualHash)) {
        return AuthStatus::InvalidCredentials;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    bool unchanged = false;
    for (const auto& user : users_) {
        if (user.id == found.id && user.login == found.login && user.salt == found.salt &&
            user.passwordHash == found.passwordHash) unchanged = true;
    }
    if (!unchanged) return AuthStatus::InvalidCredentials;
    const long long current = now();
    removeExpiredSessions(current);

    token = randomHex(TOKEN_BYTES);
    sessions_[token] = Session{found.id, current + sessionTtl_};

    userId = found.id;
    message.clear();
    return AuthStatus::Ok;
}

AuthStatus UserStore::authenticate(const std::string& token, int& userId) {
    userId = 0;

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = sessions_.find(token);
    if (it == sessions_.end()) return AuthStatus::Unauthorized;

    if (now() >= it->second.expiresAt) {
        sessions_.erase(it);
        return AuthStatus::Unauthorized;
    }

    userId = it->second.userId;
    return AuthStatus::Ok;
}

void UserStore::logout(const std::string& token) {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.erase(token);
}

bool UserStore::getLogin(int userId, std::string& login) const {
    std::lock_guard<std::mutex> lock(mutex_);

    for (const User& user : users_) {
        if (user.id == userId) {
            login = user.login;
            return true;
        }
    }

    return false;
}

std::size_t UserStore::userCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return users_.size();
}

std::size_t UserStore::sessionCount() {
    std::lock_guard<std::mutex> lock(mutex_);
    removeExpiredSessions(now());
    return sessions_.size();
}

// --------------------------------------------------
// Сохранение и загрузка
// --------------------------------------------------

namespace {
using Database = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

void sqlCheck(sqlite3* db, int result, int expected = SQLITE_OK) {
    if (result != expected) throw std::runtime_error(sqlite3_errmsg(db));
}

Database openUsersDb(const std::string& path, int flags) {
    sqlite3* raw = nullptr;
    const int rc = sqlite3_open_v2(path.c_str(), &raw, flags, nullptr);
    Database db(raw, sqlite3_close);
    if (!db) throw std::runtime_error("Cannot allocate SQLite connection");
    sqlCheck(db.get(), rc);
    sqlite3_busy_timeout(db.get(), 5000);
    return db;
}

Statement prepare(sqlite3* db, const char* sql) {
    sqlite3_stmt* raw = nullptr;
    const int rc = sqlite3_prepare_v2(db, sql, -1, &raw, nullptr);
    Statement stmt(raw, sqlite3_finalize);
    sqlCheck(db, rc);
    return stmt;
}
}

bool UserStore::initializeRoles(const std::string& path, const std::string& ownerLogin, int& ownerId, std::string& error) const {
    try {
        auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
        sqlCheck(db.get(), sqlite3_exec(db.get(),
            "CREATE TABLE IF NOT EXISTS blocked_users (user_id INTEGER PRIMARY KEY);"
            "CREATE TABLE IF NOT EXISTS block_comments (user_id INTEGER PRIMARY KEY, comment TEXT NOT NULL);"
            "CREATE TRIGGER IF NOT EXISTS clear_block_comment AFTER DELETE ON blocked_users BEGIN DELETE FROM block_comments WHERE user_id = OLD.user_id; END;"
            "CREATE TABLE IF NOT EXISTS admins (user_id INTEGER PRIMARY KEY);"
            "CREATE TABLE IF NOT EXISTS analytics_access (user_id INTEGER PRIMARY KEY);"
            "CREATE TRIGGER IF NOT EXISTS clear_analytics_access AFTER DELETE ON admins BEGIN DELETE FROM analytics_access WHERE user_id = OLD.user_id; END;"
            "CREATE TABLE IF NOT EXISTS owner (slot INTEGER PRIMARY KEY CHECK(slot = 1), user_id INTEGER NOT NULL);"
            "CREATE TABLE IF NOT EXISTS support_watchers (user_id INTEGER PRIMARY KEY);"
            "CREATE TRIGGER IF NOT EXISTS clear_support_watcher AFTER DELETE ON admins BEGIN DELETE FROM support_watchers WHERE user_id = OLD.user_id; END;"
            "CREATE TABLE IF NOT EXISTS support_tickets (id INTEGER PRIMARY KEY, user_id INTEGER NOT NULL, body TEXT NOT NULL, reply TEXT NOT NULL DEFAULT '');"
            "CREATE TABLE IF NOT EXISTS support_tags (user_id INTEGER NOT NULL, tag TEXT NOT NULL, PRIMARY KEY(user_id, tag));"
            "CREATE TABLE IF NOT EXISTS support_audit (id INTEGER PRIMARY KEY, actor TEXT NOT NULL, action TEXT NOT NULL, ticket_id INTEGER NOT NULL, at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);"
            "CREATE TRIGGER IF NOT EXISTS clear_support_tags AFTER DELETE ON admins BEGIN DELETE FROM support_tags WHERE user_id = OLD.user_id; END;", nullptr, nullptr, nullptr));
        bool tagged = false;
        bool assigned = false;
        {
            auto columns = prepare(db.get(), "PRAGMA table_info(support_tickets)");
            int columnRc;
            while ((columnRc = sqlite3_step(columns.get())) == SQLITE_ROW) {
                const std::string name(reinterpret_cast<const char*>(sqlite3_column_text(columns.get(), 1)));
                if (name == "tag") tagged = true;
                if (name == "assigned_to") assigned = true;
            }
            sqlCheck(db.get(), columnRc, SQLITE_DONE);
        }
        if (!tagged) sqlCheck(db.get(), sqlite3_exec(db.get(), "ALTER TABLE support_tickets ADD COLUMN tag TEXT NOT NULL DEFAULT 'other'", nullptr, nullptr, nullptr));
        if (!assigned) sqlCheck(db.get(), sqlite3_exec(db.get(), "ALTER TABLE support_tickets ADD COLUMN assigned_to INTEGER", nullptr, nullptr, nullptr));
        sqlCheck(db.get(), sqlite3_exec(db.get(), "CREATE TRIGGER IF NOT EXISTS clear_support_assignment AFTER DELETE ON admins BEGIN UPDATE support_tickets SET assigned_to = NULL WHERE assigned_to = OLD.user_id; END", nullptr, nullptr, nullptr));
        auto lookup = prepare(db.get(), "SELECT user_id FROM owner WHERE slot = 1");
        const int rc = sqlite3_step(lookup.get());
        if (rc == SQLITE_ROW) {
            ownerId = sqlite3_column_int(lookup.get(), 0);
            return true;
        }
        sqlCheck(db.get(), rc, SQLITE_DONE);
        if (ownerLogin.empty()) return true;
        auto insert = prepare(db.get(), "INSERT INTO owner SELECT 1, id FROM users WHERE login = ?");
        sqlCheck(db.get(), sqlite3_bind_text(insert.get(), 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT));
        sqlCheck(db.get(), sqlite3_step(insert.get()), SQLITE_DONE);
        if (sqlite3_changes(db.get()) != 1) {
            error = "Аккаунт из TASK_MANAGER_OWNER_LOGIN не найден. Сначала зарегистрируйте владельца.";
            return false;
        }
        auto stored = prepare(db.get(), "SELECT user_id FROM owner WHERE slot = 1");
        sqlCheck(db.get(), sqlite3_step(stored.get()), SQLITE_ROW);
        ownerId = sqlite3_column_int(stored.get(), 0);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

AuthStatus UserStore::updateCredentials(const std::string& path, int userId,
                                        const std::string& currentPassword, const std::string* newLogin,
                                        const std::string* newPassword, std::string& message) {
    if ((!newLogin && !newPassword) || (newLogin && !validateLogin(*newLogin, message)) ||
        (newPassword && !validatePassword(*newPassword, message))) return AuthStatus::InvalidInput;
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& user : users_) {
        if (user.id != userId) continue;
        if (currentPassword.size() > 32 || !constantTimeEquals(user.passwordHash,
                hashPassword(currentPassword, user.salt, user.iterations))) {
            message = "Неверный текущий пароль.";
            return AuthStatus::InvalidCredentials;
        }
        User updated = user;
        if (newLogin) updated.login = *newLogin;
        if (equalsNoCase(updated.login, newPassword ? *newPassword : currentPassword)) {
            message = "Пароль не должен совпадать с логином.";
            return AuthStatus::InvalidInput;
        }
        for (const auto& other : users_) {
            if (other.id != userId && equalsNoCase(other.login, updated.login)) {
                message = "Пользователь с таким логином уже существует.";
                return AuthStatus::LoginTaken;
            }
        }
        if (newPassword) {
            updated.salt = randomHex(SALT_BYTES);
            updated.iterations = iterations_;
            updated.passwordHash = hashPassword(*newPassword, updated.salt, updated.iterations);
        }
        auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
        auto stmt = prepare(db.get(), "UPDATE users SET login = ?, salt = ?, hash = ?, iterations = ? WHERE id = ?");
        auto bind = [&](int column, const std::string& value) {
            sqlCheck(db.get(), sqlite3_bind_text(stmt.get(), column, value.c_str(), -1, SQLITE_TRANSIENT));
        };
        bind(1, updated.login);
        bind(2, updated.salt);
        bind(3, updated.passwordHash);
        sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 4, updated.iterations));
        sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 5, userId));
        sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
        if (sqlite3_changes(db.get()) != 1) throw std::runtime_error("Account not found in database");
        user = std::move(updated);
        if (newPassword) {
            for (auto it = sessions_.begin(); it != sessions_.end();) {
                if (it->second.userId == userId) it = sessions_.erase(it);
                else ++it;
            }
        }
        return AuthStatus::Ok;
    }
    return AuthStatus::Unauthorized;
}

bool UserStore::analyticsAccess(const std::string& path, int id) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT 1 FROM analytics_access JOIN admins USING(user_id) WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) return true;
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return false;
}

void UserStore::setAnalyticsAccess(const std::string& path, int id, bool enabled) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    auto stmt = prepare(db.get(), enabled ? "INSERT OR IGNORE INTO analytics_access VALUES (?)" : "DELETE FROM analytics_access WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
}

std::vector<int> UserStore::analyticsCounts(const std::string& path) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT (SELECT count(*) FROM users), (SELECT count(*) FROM support_tickets), (SELECT count(*) FROM support_tickets WHERE reply = '')");
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_ROW);
    return {sqlite3_column_int(stmt.get(), 0), sqlite3_column_int(stmt.get(), 1), sqlite3_column_int(stmt.get(), 2)};
}

bool UserStore::blocked(const std::string& path, int id) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT 1 FROM blocked_users WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) return true;
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return false;
}

std::string UserStore::blockComment(const std::string& path, int id) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT comment FROM block_comments WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) return reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0));
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return {};
}

void UserStore::setBlocked(const std::string& path, int id, bool enabled, const std::string& comment) {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    sqlCheck(db.get(), sqlite3_exec(db.get(), "BEGIN IMMEDIATE", nullptr, nullptr, nullptr));
    auto stmt = prepare(db.get(), enabled ? "INSERT OR IGNORE INTO blocked_users VALUES (?)" : "DELETE FROM blocked_users WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    if (enabled) {
        auto note = prepare(db.get(), "INSERT OR REPLACE INTO block_comments VALUES (?, ?)");
        sqlCheck(db.get(), sqlite3_bind_int(note.get(), 1, id));
        sqlCheck(db.get(), sqlite3_bind_text(note.get(), 2, comment.c_str(), -1, SQLITE_TRANSIENT));
        sqlCheck(db.get(), sqlite3_step(note.get()), SQLITE_DONE);
    }
    sqlCheck(db.get(), sqlite3_exec(db.get(), "COMMIT", nullptr, nullptr, nullptr));
    if (enabled) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            if (it->second.userId == id) it = sessions_.erase(it);
            else ++it;
        }
    }
}

bool UserStore::isAdmin(const std::string& path, int userId) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT 1 FROM admins WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, userId));
    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) return true;
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return false;
}

bool UserStore::grantAdmin(const std::string& path, int userId) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    auto stmt = prepare(db.get(), "INSERT OR IGNORE INTO admins SELECT id FROM users WHERE id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, userId));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    if (sqlite3_changes(db.get()) != 0) return true;
    return isAdmin(path, userId);
}

bool UserStore::revokeAdmin(const std::string& path, int userId) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    auto target = prepare(db.get(), "SELECT 1 FROM users WHERE id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(target.get(), 1, userId));
    const int rc = sqlite3_step(target.get());
    if (rc == SQLITE_DONE) return false;
    sqlCheck(db.get(), rc, SQLITE_ROW);
    target.reset();
    auto stmt = prepare(db.get(), "DELETE FROM admins WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, userId));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    return true;
}

std::vector<UserStore::Account> UserStore::listAccounts(const std::string& path) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT id, login, admins.user_id IS NOT NULL, support_watchers.user_id IS NOT NULL FROM users LEFT JOIN admins ON admins.user_id = users.id LEFT JOIN support_watchers ON support_watchers.user_id = users.id ORDER BY login");
    std::vector<Account> accounts;
    int rc;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        accounts.push_back({sqlite3_column_int(stmt.get(), 0),
                            reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 1)),
                            sqlite3_column_int(stmt.get(), 2) != 0, sqlite3_column_int(stmt.get(), 3) != 0});
    }
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return accounts;
}

bool UserStore::setSupportNotifications(const std::string& path, int id, bool enabled) const {
    if (!isAdmin(path, id)) return false;
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    auto stmt = prepare(db.get(), enabled ? "INSERT OR IGNORE INTO support_watchers VALUES (?)" : "DELETE FROM support_watchers WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    return true;
}

bool UserStore::supportNotifications(const std::string& path, int id) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT 1 FROM support_watchers WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, id));
    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) return true;
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return false;
}

int UserStore::pendingTickets(const std::string& path, int scopedAdmin) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT count(*) FROM support_tickets t WHERE reply = '' AND (?1 = 0 OR EXISTS (SELECT 1 FROM support_tags s WHERE s.user_id = ?1 AND s.tag = t.tag))");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, scopedAdmin));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_ROW);
    return sqlite3_column_int(stmt.get(), 0);
}

void UserStore::createTicket(const std::string& path, int userId, const std::string& text, const std::string& tag) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    auto stmt = prepare(db.get(), "INSERT INTO support_tickets(user_id, body, tag) VALUES (?, ?, ?)");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, userId));
    sqlCheck(db.get(), sqlite3_bind_text(stmt.get(), 2, text.data(), static_cast<int>(text.size()), SQLITE_TRANSIENT));
    sqlCheck(db.get(), sqlite3_bind_text(stmt.get(), 3, tag.c_str(), -1, SQLITE_TRANSIENT));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
}

std::vector<UserStore::Ticket> UserStore::listTickets(const std::string& path, int userId, int scopedAdmin) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT t.id, u.login, t.body, t.reply, t.tag, t.assigned_to, coalesce(a.login, '') FROM support_tickets t JOIN users u ON t.user_id = u.id LEFT JOIN users a ON a.id = t.assigned_to WHERE (?1 = 0 OR t.user_id = ?1) AND (?2 = 0 OR EXISTS (SELECT 1 FROM support_tags s WHERE s.user_id = ?2 AND s.tag = t.tag)) ORDER BY t.id DESC");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, userId));
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 2, scopedAdmin));
    std::vector<Ticket> tickets;
    int rc;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        auto text = [&](int column) { return reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), column)); };
        tickets.push_back({sqlite3_column_int(stmt.get(), 0), text(1), text(2), text(3), text(4), sqlite3_column_int(stmt.get(), 5), text(6)});
    }
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return tickets;
}

namespace {
void execSql(sqlite3* db, const char* sql) {
    sqlCheck(db, sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
}

void recordSupportAction(sqlite3* db, int actor, const std::string& action, int ticketId) {
    auto stmt = prepare(db, "INSERT INTO support_audit(actor, action, ticket_id) SELECT login, ?, ? FROM users WHERE id = ?");
    sqlCheck(db, sqlite3_bind_text(stmt.get(), 1, action.c_str(), -1, SQLITE_TRANSIENT));
    sqlCheck(db, sqlite3_bind_int(stmt.get(), 2, ticketId));
    sqlCheck(db, sqlite3_bind_int(stmt.get(), 3, actor));
    sqlCheck(db, sqlite3_step(stmt.get()), SQLITE_DONE);
}
}

bool UserStore::changeTicket(const std::string& path, int ticketId, int actor, bool owner, bool retag, const std::string& value) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    execSql(db.get(), "BEGIN IMMEDIATE");
    auto stmt = prepare(db.get(), retag
        ? "UPDATE support_tickets SET tag = ?1, assigned_to = CASE WHEN assigned_to IN (SELECT user_id FROM support_tags WHERE tag = ?1) THEN assigned_to ELSE NULL END WHERE id = ?2 AND (?3 = 0 OR (tag IN (SELECT tag FROM support_tags WHERE user_id = ?3) AND ?1 IN (SELECT tag FROM support_tags WHERE user_id = ?3)))"
        : "UPDATE support_tickets SET reply = CASE WHEN reply = '' THEN ?1 ELSE reply || char(10) || char(10) || ?1 END WHERE id = ?2 AND (?3 = 0 OR tag IN (SELECT tag FROM support_tags WHERE user_id = ?3))");
    sqlCheck(db.get(), sqlite3_bind_text(stmt.get(), 1, value.c_str(), -1, SQLITE_TRANSIENT));
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 2, ticketId));
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 3, owner ? 0 : actor));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    if (sqlite3_changes(db.get()) != 1) return false;
    recordSupportAction(db.get(), actor, retag ? "Тег изменён: " + value : "Отправлен ответ", ticketId);
    execSql(db.get(), "COMMIT");
    return true;
}

bool UserStore::assignTicket(const std::string& path, int ticketId, int actor, int admin) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    execSql(db.get(), "BEGIN IMMEDIATE");
    auto stmt = prepare(db.get(), "UPDATE support_tickets SET assigned_to = NULLIF(?1, 0) WHERE id = ?2 AND (?1 = 0 OR EXISTS (SELECT 1 FROM admins a JOIN support_tags s ON s.user_id = a.user_id WHERE a.user_id = ?1 AND s.tag = support_tickets.tag))");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, admin));
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 2, ticketId));
    sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    if (sqlite3_changes(db.get()) != 1) return false;
    recordSupportAction(db.get(), actor, admin ? "Назначен администратор ID " + std::to_string(admin) : "Назначение снято", ticketId);
    execSql(db.get(), "COMMIT");
    return true;
}

bool UserStore::setSupportTags(const std::string& path, int actor, int admin, const std::vector<std::string>& tags) const {
    if (!isAdmin(path, admin)) return false;
    std::string login;
    if (!getLogin(admin, login)) return false;
    auto db = openUsersDb(path, SQLITE_OPEN_READWRITE);
    execSql(db.get(), "BEGIN IMMEDIATE");
    auto previous = prepare(db.get(), "SELECT 1 FROM support_tags WHERE user_id = ? AND tag = ?");
    bool added = false;
    for (const auto& tag : tags) {
        sqlCheck(db.get(), sqlite3_bind_int(previous.get(), 1, admin));
        sqlCheck(db.get(), sqlite3_bind_text(previous.get(), 2, tag.c_str(), -1, SQLITE_TRANSIENT));
        const int rc = sqlite3_step(previous.get());
        if (rc == SQLITE_DONE) added = true;
        else sqlCheck(db.get(), rc, SQLITE_ROW);
        sqlCheck(db.get(), sqlite3_reset(previous.get()));
    }
    if (added) {
        auto watcher = prepare(db.get(), "INSERT OR IGNORE INTO support_watchers VALUES (?)");
        sqlCheck(db.get(), sqlite3_bind_int(watcher.get(), 1, admin));
        sqlCheck(db.get(), sqlite3_step(watcher.get()), SQLITE_DONE);
    }
    auto clear = prepare(db.get(), "DELETE FROM support_tags WHERE user_id = ?");
    sqlCheck(db.get(), sqlite3_bind_int(clear.get(), 1, admin));
    sqlCheck(db.get(), sqlite3_step(clear.get()), SQLITE_DONE);
    for (const auto& tag : tags) {
        auto stmt = prepare(db.get(), "INSERT OR IGNORE INTO support_tags VALUES (?, ?)");
        sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, admin));
        sqlCheck(db.get(), sqlite3_bind_text(stmt.get(), 2, tag.c_str(), -1, SQLITE_TRANSIENT));
        sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
    }
    auto unassign = prepare(db.get(), "UPDATE support_tickets SET assigned_to = NULL WHERE assigned_to = ?1 AND tag NOT IN (SELECT tag FROM support_tags WHERE user_id = ?1)");
    sqlCheck(db.get(), sqlite3_bind_int(unassign.get(), 1, admin));
    sqlCheck(db.get(), sqlite3_step(unassign.get()), SQLITE_DONE);
    recordSupportAction(db.get(), actor, "Изменён доступ к тегам: " + login, 0);
    execSql(db.get(), "COMMIT");
    return true;
}

std::vector<std::string> UserStore::supportTags(const std::string& path, int admin) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT tag FROM support_tags WHERE user_id = ? ORDER BY tag");
    sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, admin));
    std::vector<std::string> tags;
    int rc;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) tags.emplace_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0)));
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return tags;
}

std::vector<UserStore::SupportAudit> UserStore::supportAudit(const std::string& path) const {
    auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
    auto stmt = prepare(db.get(), "SELECT actor, action, at, ticket_id FROM support_audit ORDER BY id DESC LIMIT 200");
    std::vector<SupportAudit> audit;
    int rc;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        auto text = [&](int i) { return reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), i)); };
        audit.push_back({text(0), text(1), text(2), sqlite3_column_int(stmt.get(), 3)});
    }
    sqlCheck(db.get(), rc, SQLITE_DONE);
    return audit;
}

bool UserStore::saveToDatabase(const std::string& path, std::string& error) const {
    std::lock_guard<std::mutex> lock(mutex_);
    try {
        auto db = openUsersDb(path, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        auto exec = [&](const char* sql) { sqlCheck(db.get(), sqlite3_exec(db.get(), sql, nullptr, nullptr, nullptr)); };
        exec("BEGIN IMMEDIATE");
        exec("CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY, login TEXT NOT NULL COLLATE NOCASE UNIQUE, salt TEXT NOT NULL, hash TEXT NOT NULL, iterations INTEGER NOT NULL)");
        exec("DELETE FROM users");
        auto stmt = prepare(db.get(), "INSERT INTO users VALUES (?, ?, ?, ?, ?)");
        for (const User& user : users_) {
            auto text = [&](int column, const std::string& value) {
                sqlCheck(db.get(), sqlite3_bind_text(stmt.get(), column, value.c_str(), -1, SQLITE_TRANSIENT));
            };
            sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 1, user.id));
            text(2, user.login);
            text(3, user.salt);
            text(4, user.passwordHash);
            sqlCheck(db.get(), sqlite3_bind_int(stmt.get(), 5, user.iterations));
            sqlCheck(db.get(), sqlite3_step(stmt.get()), SQLITE_DONE);
            sqlCheck(db.get(), sqlite3_reset(stmt.get()));
        }
        exec("COMMIT");
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool UserStore::loadFromDatabase(const std::string& path, std::string& error) {
    try {
        auto db = openUsersDb(path, SQLITE_OPEN_READONLY);
        auto stmt = prepare(db.get(), "SELECT id, login, salt, hash, iterations FROM users ORDER BY id");
        json data = json::array();
        int rc;
        while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
            auto text = [&](int column) -> std::string {
                const auto* value = sqlite3_column_text(stmt.get(), column);
                if (!value) throw std::runtime_error("NULL in users table");
                return {reinterpret_cast<const char*>(value), static_cast<std::size_t>(sqlite3_column_bytes(stmt.get(), column))};
            };
            data.push_back({{"id", sqlite3_column_int64(stmt.get(), 0)}, {"login", text(1)},
                            {"salt", text(2)}, {"hash", text(3)}, {"iterations", sqlite3_column_int64(stmt.get(), 4)}});
        }
        sqlCheck(db.get(), rc, SQLITE_DONE);
        std::istringstream input(data.dump());
        return loadRecords(input, error);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool UserStore::saveToFile(const std::string& path, std::string& error) const {
    json data = json::array();

    {
        std::lock_guard<std::mutex> lock(mutex_);

        for (const User& user : users_) {
            data.push_back({
                {"id", user.id},
                {"login", user.login},
                {"salt", user.salt},
                {"hash", user.passwordHash},
                {"iterations", user.iterations}
            });
        }
    }

    const std::string temporary = path + ".tmp";

    {
        std::ofstream file(temporary, std::ios::binary);

        if (!file.is_open()) {
            error = "Не удалось создать файл пользователей: " + path;
            return false;
        }

        file << data.dump(4);

        if (!file.good()) {
            error = "Ошибка при записи файла пользователей.";
            return false;
        }
    }

    std::error_code code;
    fs::rename(temporary, path, code);

    if (code) {
        std::remove(temporary.c_str());
        error = "Не удалось сохранить файл пользователей: " + code.message();
        return false;
    }

    error.clear();
    return true;
}

bool UserStore::loadFromFile(const std::string& path, std::string& error) {
    std::ifstream file(path, std::ios::binary);

    if (!file.is_open()) {
        error = "Не удалось открыть файл пользователей: " + path;
        return false;
    }

    return loadRecords(file, error);
}

bool UserStore::loadRecords(std::istream& file, std::string& error) {
    std::vector<User> loaded;
    int maxId = 0;

    try {
        json data = json::parse(file);

        if (!data.is_array()) {
            error = "Файл пользователей должен содержать массив.";
            return false;
        }

        std::set<int> ids;
        std::vector<std::string> logins;

        for (const auto& item : data) {
            if (!item.is_object() ||
                !item.contains("id") || !item["id"].is_number_integer() ||
                !item.contains("login") || !item["login"].is_string() ||
                !item.contains("salt") || !item["salt"].is_string() ||
                !item.contains("hash") || !item["hash"].is_string() ||
                !item.contains("iterations") || !item["iterations"].is_number_integer()) {
                error = "Некорректная запись пользователя в файле.";
                return false;
            }

            User user;
            const long long idValue = item["id"].get<long long>();
            const long long iterationsValue = item["iterations"].get<long long>();

            if (idValue <= 0 || idValue >= 2147483647LL ||
                iterationsValue < 1 || iterationsValue > 2147483647LL) {
                error = "Некорректные данные пользователя в файле.";
                return false;
            }

            user.id = static_cast<int>(idValue);
            user.login = item["login"].get<std::string>();
            user.salt = item["salt"].get<std::string>();
            user.passwordHash = item["hash"].get<std::string>();
            user.iterations = static_cast<int>(iterationsValue);

            std::string loginError;

            if (user.id <= 0 || user.iterations < 1 ||
                !validateLoginFormat(user.login, loginError) ||
                !isHex(user.salt, SALT_BYTES * 2) ||
                !isHex(user.passwordHash, HASH_BYTES * 2)) {
                error = "Некорректные данные пользователя в файле.";
                return false;
            }

            if (!ids.insert(user.id).second) {
                error = "В файле повторяется ID пользователя: " + std::to_string(user.id);
                return false;
            }

            for (const std::string& existing : logins) {
                if (equalsNoCase(existing, user.login)) {
                    error = "В файле повторяется логин: " + user.login;
                    return false;
                }
            }

            logins.push_back(user.login);
            if (user.id > maxId) maxId = user.id;
            loaded.push_back(user);
        }
    }
    catch (const json::exception& e) {
        error = std::string("Ошибка чтения файла пользователей: ") + e.what();
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    users_ = std::move(loaded);
    nextId_ = maxId + 1;
    sessions_.clear();

    error.clear();
    return true;
}

// --------------------------------------------------
// Данные пользователя
// --------------------------------------------------

std::string userTasksPath(const std::string& dataDir, int userId) {
    return (fs::path(dataDir) / "users" / std::to_string(userId) / "tasks.json").string();
}

bool ensureUserDataDir(const std::string& dataDir, int userId, std::string& error) {
    std::error_code code;
    fs::create_directories(fs::path(dataDir) / "users" / std::to_string(userId), code);

    if (code) {
        error = "Не удалось создать папку данных пользователя: " + code.message();
        return false;
    }

    error.clear();
    return true;
}
