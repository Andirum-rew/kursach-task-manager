#pragma once
// Общие текстовые утилиты (UTF-8): регистронезависимое сравнение латиницы и кириллицы.
#include <string>

// Удаляет пробельные символы (пробел, \t, \r, \n) в начале и конце строки.
std::string trim(const std::string& str);

// Приводит строку UTF-8 к нижнему регистру.
// Поддерживает ASCII и кириллицу (А–Я, Ё, а также Ђ…Џ, Ґ).
// Некорректные байты и остальные символы копируются без изменений.
std::string toLowerUtf8(const std::string& text);

// Сравнивает строки без учёта регистра БЕЗ создания копий.
// Возвращает <0, 0, >0 (как strcmp). Порядок — по кодовым точкам Unicode
// нижнего регистра; "ё" идёт после "я" (так же, как у обычной побайтовой сортировки).
int compareNoCase(const std::string& a, const std::string& b);

// true, если строки равны без учёта регистра.
bool equalsNoCase(const std::string& a, const std::string& b);

// true, если text содержит needle без учёта регистра (пустой needle -> true).
bool containsNoCase(const std::string& text, const std::string& needle);
