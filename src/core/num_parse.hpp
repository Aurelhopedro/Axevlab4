#pragma once

// Lectura de numeros desde texto que funciona tambien en el NDK de Android:
// std::from_chars para float/double no existe en el libc++ del NDK 26, asi que para tipos de
// coma flotante se usa strtod. Mismo contrato que from_chars: true si se leyo un numero (no exige
// consumir todo el rango).

#include <charconv>
#include <cstdlib>
#include <string>
#include <system_error>
#include <type_traits>

template <class T> bool parseNum(const char* first, const char* last, T& value) {
    if constexpr (std::is_floating_point_v<T>) {
        if (first >= last)
            return false;
        const std::string tmp(first, last); // strtod necesita terminador nulo
        char* end = nullptr;
        const double parsed = std::strtod(tmp.c_str(), &end);
        if (end == tmp.c_str())
            return false;
        value = static_cast<T>(parsed);
        return true;
    } else {
        return std::from_chars(first, last, value).ec == std::errc{};
    }
}
