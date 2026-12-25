#pragma once
#include "text.hpp"
#include <windows.h>
#include <cwchar>
#include <string>

namespace paw {
template<size_t n> void copyText(wchar_t (&to)[n],const std::wstring& text) {wcsncpy_s(to,text.c_str(),_TRUNCATE);}
// One formatted line, whatever its length in the current language.
template<class... Values> std::wstring format(Text id,Values... values) {
    wchar_t text[512]{};
    _snwprintf_s(text,_TRUNCATE,tr(id),values...);
    return text;
}
} // namespace paw
