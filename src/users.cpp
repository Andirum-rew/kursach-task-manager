#include "users.h"

#include "crypto.h"
#include "text_utils.h"

#include <nlohmann/json.hpp>

#include <algorithm>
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

bool validateLogin(const std::string& login, std::string& error) {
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

    // Recheck under the session lock: a block may have landed during hashing.
    const auto account = std::find_if(users_.begin(), users_.end(), [&](const User& user) {
        return user.id == found.id && user.passwordHash == found.passwordHash;
    });
    if (account == users_.end() || account->blocked) return AuthStatus::InvalidCredentials;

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

bool UserStore::configureAdmins(const std::vector<std::string>& logins, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<int> ids;
    for (const auto& login : logins) {
        const auto it = std::find_if(users_.begin(), users_.end(), [&](const User& user) {
            return equalsNoCase(user.login, login);
        });
        if (it == users_.end() || it->blocked) {
            error = "VELNORA_ADMIN_LOGINS: нужен существующий незаблокированный аккаунт: " + login;
            return false;
        }
        ids.push_back(it->id);
    }
    adminIds_ = std::move(ids);
    return true;
}

bool UserStore::isAdmin(int userId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::find(adminIds_.begin(), adminIds_.end(), userId) != adminIds_.end();
}

std::vector<AccountInfo> UserStore::listAccounts() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AccountInfo> accounts;
    for (const auto& user : users_) {
        const bool admin = std::find(adminIds_.begin(), adminIds_.end(), user.id) != adminIds_.end();
        accounts.push_back({user.id, user.login, admin, user.blocked});
    }
    return accounts;
}

BlockStatus UserStore::setBlocked(int userId, bool blocked, const std::string& path, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (std::find(adminIds_.begin(), adminIds_.end(), userId) != adminIds_.end()) {
        return BlockStatus::Protected;
    }
    for (auto& user : users_) {
        if (user.id != userId) continue;
        if (user.blocked == blocked) return BlockStatus::Ok;
        user.blocked = blocked;
        if (!saveLocked(path, error)) {
            user.blocked = !blocked;
            return BlockStatus::SaveFailed;
        }
        if (blocked) {
            for (auto it = sessions_.begin(); it != sessions_.end();) {
                if (it->second.userId == userId) it = sessions_.erase(it);
                else ++it;
            }
        }
        return BlockStatus::Ok;
    }
    return BlockStatus::NotFound;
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

bool UserStore::saveToFile(const std::string& path, std::string& error) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return saveLocked(path, error);
}

bool UserStore::saveLocked(const std::string& path, std::string& error) const {
    json data = json::array();
    for (const User& user : users_) {
        data.push_back({
            {"id", user.id},
            {"login", user.login},
            {"salt", user.salt},
            {"hash", user.passwordHash},
            {"iterations", user.iterations},
            {"blocked", user.blocked}
        });
    }

    const std::string temporary = path + ".tmp";

    {
        std::ofstream file(temporary, std::ios::binary);

        if (!file.is_open()) {
            error = "Не удалось создать файл пользователей: " + path;
            return false;
        }

        file << data.dump(4);

        file.close();
        if (!file.good()) {
            std::remove(temporary.c_str());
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

            if (idValue <= 0 || idValue > 2147483647LL ||
                iterationsValue < 1 || iterationsValue > 2147483647LL) {
                error = "Некорректные данные пользователя в файле.";
                return false;
            }

            user.id = static_cast<int>(idValue);
            user.login = item["login"].get<std::string>();
            user.salt = item["salt"].get<std::string>();
            user.passwordHash = item["hash"].get<std::string>();
            user.iterations = static_cast<int>(iterationsValue);
            user.blocked = item.value("blocked", false);

            std::string loginError;

            if (user.id <= 0 || user.iterations < 1 ||
                !validateLogin(user.login, loginError) ||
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
    adminIds_.clear();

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
