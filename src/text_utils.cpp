#include "text_utils.h"

#include <cstddef>

namespace {

// Декодирует один символ UTF-8, начиная с позиции i.
// При ошибке возвращает байт как есть (кодовая точка = значению байта, len = 1).
unsigned decode(const std::string& s, size_t i, size_t& len) {
    unsigned char c = static_cast<unsigned char>(s[i]);

    if (c < 0x80) {
        len = 1;
        return c;
    }

    if ((c & 0xE0) == 0xC0 && i + 1 < s.size() &&
        (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80) {
        len = 2;
        return ((c & 0x1Fu) << 6) |
               (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
    }

    // 3- и 4-байтовые символы нам не нужны для смены регистра:
    // пропускаем их по одному байту, сохраняя значение.
    len = 1;
    return c | 0x80000000u; // метка "сырой байт", чтобы не спутать с кодовой точкой
}

// Нижний регистр для одной кодовой точки.
unsigned lowerCode(unsigned cp) {
    if (cp >= 'A' && cp <= 'Z') return cp + 32;
    if (cp >= 0x0410 && cp <= 0x042F) return cp + 32; // А–Я -> а–я
    if (cp >= 0x0400 && cp <= 0x040F) return cp + 80; // Ё, Ђ, … -> ё, ђ, …
    if (cp >= 0x0490 && cp <= 0x04BF && cp % 2 == 0) return cp + 1; // Ґ и др.
    return cp;
}

void encode(unsigned cp, std::string& out) {
    if (cp & 0x80000000u) {              // сырой байт
        out += static_cast<char>(cp & 0xFFu);
    } else if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else {                             // здесь всегда 2 байта (до U+07FF)
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

unsigned lowerAt(const std::string& s, size_t i, size_t& len) {
    unsigned cp = decode(s, i, len);
    return (cp & 0x80000000u) ? cp : lowerCode(cp);
}

} // namespace

std::string trim(const std::string& str) {
    const std::string whitespace = " \t\r\n";

    const size_t first = str.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        return "";
    }

    const size_t last = str.find_last_not_of(whitespace);
    return str.substr(first, last - first + 1);
}

std::string toLowerUtf8(const std::string& text) {
    std::string result;
    result.reserve(text.size());

    size_t i = 0;
    while (i < text.size()) {
        size_t len = 1;
        encode(lowerAt(text, i, len), result);
        i += len;
    }

    return result;
}

int compareNoCase(const std::string& a, const std::string& b) {
    size_t i = 0;
    size_t j = 0;

    while (i < a.size() && j < b.size()) {
        size_t lenA = 1;
        size_t lenB = 1;

        unsigned ca = lowerAt(a, i, lenA);
        unsigned cb = lowerAt(b, j, lenB);

        if (ca != cb) {
            return ca < cb ? -1 : 1;
        }

        i += lenA;
        j += lenB;
    }

    if (i < a.size()) return 1;
    if (j < b.size()) return -1;
    return 0;
}

bool equalsNoCase(const std::string& a, const std::string& b) {
    return compareNoCase(a, b) == 0;
}

bool containsNoCase(const std::string& text, const std::string& needle) {
    if (needle.empty()) return true;
    return toLowerUtf8(text).find(toLowerUtf8(needle)) != std::string::npos;
}
