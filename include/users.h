#pragma once
// Пользователи и вход в систему (без HTTP): регистрация, вход по логину и паролю,
// сессии по случайному токену, сохранение пользователей в SQLite.
// Права администратора не дают доступа к чужим задачам.
//
// Соответствие статусов HTTP-кодам (для сервера):
//   Ok                  -> 200 / 201
//   InvalidInput        -> 400  (при регистрации: подробное сообщение о требованиях)
//   LoginTaken          -> 409
//   InvalidCredentials  -> 401  (при входе ВСЕГДА одно сообщение: «Неверный логин или пароль»)
//   Unauthorized        -> 401  (нет токена, он неизвестен или просрочен -> перенаправить на вход)
#include <cstddef>
#include <functional>
#include <map>
#include <iosfwd>
#include <mutex>
#include <string>
#include <vector>

enum class AuthStatus {
    Ok,
    InvalidInput,
    LoginTaken,
    InvalidCredentials,
    Unauthorized
};

// Единственное сообщение при неудачном входе. Не раскрывает, что именно неверно,
// и не напоминает о требованиях к длине.
extern const char* const INVALID_CREDENTIALS_MESSAGE;

struct User {
    int id = 0;
    std::string login;
    std::string salt;          // hex, 16 байт
    std::string passwordHash;  // hex, PBKDF2-HMAC-SHA256, 32 байта
    int iterations = 0;        // число итераций, с которым посчитан хеш
};

// Требования к логину: 3–32 символа, латинские буквы, цифры и _ . -, начинается с буквы или цифры.
bool validateLogin(const std::string& login, std::string& error);

// Требования к паролю: 8–32 символа, без управляющих символов.
bool validatePassword(const std::string& password, std::string& error);

class UserStore {
public:
    // iterations — стоимость хеширования (в тестах можно уменьшить);
    // sessionTtlSeconds — срок жизни сессии; clock — источник времени в секундах
    // (по умолчанию системные часы, в тестах подменяется).
    explicit UserStore(int iterations = 10000,
                       long long sessionTtlSeconds = 24 * 60 * 60,
                       std::function<long long()> clock = nullptr);

    // Регистрация. При успехе userId — идентификатор нового пользователя.
    // Логины уникальны без учёта регистра.
    AuthStatus registerUser(const std::string& login, const std::string& password,
                            int& userId, std::string& message);

    // Вход. При успехе возвращает токен сессии (64 hex-символа).
    // Любая неудача даёт InvalidCredentials и INVALID_CREDENTIALS_MESSAGE.
    AuthStatus login(const std::string& login, const std::string& password,
                     std::string& token, int& userId, std::string& message);

    // Проверка токена. Просроченный токен удаляется.
    AuthStatus authenticate(const std::string& token, int& userId);

    // Выход: токен перестаёт действовать (неизвестный токен игнорируется).
    void logout(const std::string& token);

    bool getLogin(int userId, std::string& login) const;
    std::size_t userCount() const;
    std::size_t sessionCount();

    // Сохранение и загрузка пользователей (сессии не сохраняются: после перезапуска нужен новый вход).
    // Запись идёт во временный файл с последующим переименованием.
    // При ошибке загрузки текущие данные не меняются.
    bool saveToFile(const std::string& path, std::string& error) const;
    bool loadFromFile(const std::string& path, std::string& error);

    bool saveToDatabase(const std::string& path, std::string& error) const;
    bool loadFromDatabase(const std::string& path, std::string& error);

    bool initializeRoles(const std::string& path, const std::string& ownerLogin, int& ownerId, std::string& error) const;
    AuthStatus updateCredentials(const std::string& path, int userId,
                                 const std::string& currentPassword, const std::string* newLogin,
                                 const std::string* newPassword, std::string& message);
    bool analyticsAccess(const std::string&, int) const;
    void setAnalyticsAccess(const std::string&, int, bool) const;
    std::vector<int> analyticsCounts(const std::string&) const;
    bool blocked(const std::string&, int) const;
    std::string blockComment(const std::string&, int) const;
    void setBlocked(const std::string&, int, bool, const std::string&);
    bool isAdmin(const std::string& path, int userId) const;
    bool grantAdmin(const std::string& path, int userId) const;
    bool revokeAdmin(const std::string& path, int userId) const;
    struct Account {
        int id;
        std::string login;
        bool admin;
        bool supportNotifications;
    };
    struct Ticket {
        int id;
        std::string login;
        std::string text;
        std::string reply;
        std::string tag;
        int assignedTo;
        std::string assignee;
    };
    struct SupportAudit {
        std::string actor, action, at;
        int ticketId;
    };
    std::vector<Account> listAccounts(const std::string& path) const;
    bool setSupportNotifications(const std::string& path, int id, bool enabled) const;
    bool supportNotifications(const std::string& path, int id) const;
    int pendingTickets(const std::string& path, int scopedAdmin) const;
    void createTicket(const std::string& path, int userId, const std::string& text, const std::string& tag) const;
    std::vector<Ticket> listTickets(const std::string& path, int userId, int scopedAdmin) const;
    bool changeTicket(const std::string& path, int ticketId, int actor, bool owner, bool retag, const std::string& value) const;
    bool assignTicket(const std::string& path, int ticketId, int actor, int admin) const;
    bool setSupportTags(const std::string& path, int actor, int admin, const std::vector<std::string>& tags) const;
    std::vector<std::string> supportTags(const std::string& path, int admin) const;
    std::vector<SupportAudit> supportAudit(const std::string& path) const;

private:
    bool loadRecords(std::istream& input, std::string& error);
    struct Session {
        int userId;
        long long expiresAt;
    };

    long long now() const;
    std::string hashPassword(const std::string& password, const std::string& saltHex,
                             int iterations) const;
    void removeExpiredSessions(long long currentTime);

    mutable std::mutex mutex_;
    std::vector<User> users_;
    std::map<std::string, Session> sessions_;
    int nextId_ = 1;
    int iterations_;
    long long sessionTtl_;
    std::function<long long()> clock_;
};

// Путь к файлу задач пользователя: <dataDir>/users/<id>/tasks.json.
// У каждого пользователя свой файл, поэтому задачи разных пользователей не пересекаются.
std::string userTasksPath(const std::string& dataDir, int userId);

// Создаёт папку данных пользователя (если её нет).
bool ensureUserDataDir(const std::string& dataDir, int userId, std::string& error);
