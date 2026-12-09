#pragma once
// Криптографические примитивы для хранения паролей (учебная реализация):
// SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256, случайные байты, шестнадцатеричная запись.
//
// Байты хранятся в std::string (в ней допустимы любые значения, включая 0).
// ВАЖНО: в промышленной системе используют проверенные библиотеки (bcrypt, argon2, libsodium).
// Здесь реализация написана самостоятельно и проверена эталонными векторами из RFC и NIST.
#include <cstddef>
#include <string>

// SHA-256: возвращает 32 «сырых» байта.
std::string sha256(const std::string& data);

// HMAC-SHA256 (RFC 2104): возвращает 32 «сырых» байта.
std::string hmacSha256(const std::string& key, const std::string& data);

// PBKDF2-HMAC-SHA256 (RFC 8018): возвращает dkLen «сырых» байт.
// iterations должно быть >= 1.
std::string pbkdf2HmacSha256(const std::string& password,
                             const std::string& salt,
                             int iterations,
                             std::size_t dkLen);

// Сырые байты -> строка из шестнадцатеричных цифр в нижнем регистре.
std::string toHex(const std::string& bytes);

// Шестнадцатеричная строка -> сырые байты. false, если строка некорректна
// (нечётная длина или символы вне 0-9, a-f, A-F).
bool fromHex(const std::string& hex, std::string& bytes);

// Сравнение за время, не зависящее от места первого отличия.
bool constantTimeEquals(const std::string& a, const std::string& b);

// byteCount случайных байт из системного источника, в виде hex (длина 2 * byteCount).
std::string randomHex(std::size_t byteCount);
