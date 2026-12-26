/* CursorLock - core/keyword.cpp */
#include "keyword.h"
#include "text.h"
#include <wchar.h>

std::vector<std::wstring> ParseKeywordList(const std::wstring& csv) {
    std::vector<std::wstring> out;
    for (size_t start = 0; ; ) {
        const size_t comma = csv.find(L',', start);
        std::wstring item = Trim(comma == std::wstring::npos ? csv.substr(start) : csv.substr(start, comma - start));
        if (!item.empty()) out.push_back(std::move(item));
        if (comma == std::wstring::npos) break;
        start = comma + 1;
    }
    return out;
}

std::wstring JoinKeywordList(const std::vector<std::wstring>& v) {
    std::wstring s;
    for (size_t i = 0; i < v.size(); ++i) { if (i) s += L','; s += v[i]; }
    return s;
}

bool NameMatchesAny(const std::wstring& processName, const std::vector<std::wstring>& keywords, bool exactMatch) {
    if (processName.empty() || keywords.empty()) return false;
    const std::wstring proc = ToLower(processName);
    for (const auto& raw : keywords) {
        const std::wstring k = ToLower(Trim(raw));
        if (k.empty()) continue;
        if (exactMatch ? (proc == k) : (proc.find(k) != std::wstring::npos)) return true;
    }
    return false;
}

int IndexOfName(const std::vector<std::wstring>& names, const std::wstring& name) {
    for (size_t i = 0; i < names.size(); ++i)
        if (_wcsicmp(names[i].c_str(), name.c_str()) == 0) return (int)i;
    return -1;
}

std::vector<std::wstring> MergeSelection(const std::vector<std::wstring>& listedNames, const std::vector<bool>& listedChecked,
                                         const std::vector<std::wstring>& oldKeywords) {
    std::vector<std::wstring> out;
    auto pushUnique = [&](const std::wstring& s) {
        if (!s.empty() && IndexOfName(out, s) < 0) out.push_back(s);
    };
    for (size_t i = 0; i < listedNames.size() && i < listedChecked.size(); ++i)
        if (listedChecked[i]) pushUnique(listedNames[i]);
    for (const auto& old : oldKeywords)
        if (!old.empty() && IndexOfName(listedNames, old) < 0) pushUnique(old);
    return out;
}
