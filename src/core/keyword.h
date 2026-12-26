/* CursorLock - core/keyword.h | 关键字列表解析、匹配与勾选合并（纯逻辑） */
#pragma once
#include <string>
#include <vector>

std::vector<std::wstring> ParseKeywordList(const std::wstring& csv);
std::wstring              JoinKeywordList(const std::vector<std::wstring>& v);
bool                      NameMatchesAny(const std::wstring& processName, const std::vector<std::wstring>& keywords, bool exactMatch = false);
int                       IndexOfName(const std::vector<std::wstring>& names, const std::wstring& name);
std::vector<std::wstring> MergeSelection(const std::vector<std::wstring>& listedNames, const std::vector<bool>& listedChecked,
                                         const std::vector<std::wstring>& oldKeywords);
