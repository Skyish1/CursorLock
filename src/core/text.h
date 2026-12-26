/* CursorLock - core/text.h | 纯逻辑字符串与路径工具 */
#pragma once
#include <cwctype>
#include <string>

inline std::wstring Trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

inline std::wstring ToLower(const std::wstring& s) {
    std::wstring r = s;
    for (wchar_t& c : r) c = (c >= L'A' && c <= L'Z') ? (wchar_t)(c - L'A' + L'a') : (wchar_t)towlower(c);
    return r;
}

inline std::wstring FileNameNoExt(const std::wstring& fullPath) {
    const size_t sl = fullPath.find_last_of(L"\\/");
    std::wstring f = (sl == std::wstring::npos) ? fullPath : fullPath.substr(sl + 1);
    const size_t dot = f.rfind(L'.');
    if (dot != std::wstring::npos && dot > 0) f.resize(dot);
    return f;
}
