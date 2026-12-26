/* CursorLock - core/settings.cpp */
#include "settings.h"
#include "keyword.h"
#include "text.h"
#include <limits.h>
#include <stdio.h>

namespace {

bool TryParseBool(const std::wstring& v, bool& out) {
    const std::wstring s = ToLower(Trim(v));
    if (s == L"1" || s == L"true"  || s == L"yes" || s == L"on")  { out = true;  return true; }
    if (s == L"0" || s == L"false" || s == L"no"  || s == L"off") { out = false; return true; }
    return false;
}

bool ParseBool(const std::wstring& v, bool def) {
    bool b = def;
    return TryParseBool(v, b) ? b : def;
}

UINT ParseUInt(const std::wstring& v, UINT def) {
    const std::wstring s = Trim(v);
    if (s.empty()) return def;
    UINT n = 0;
    for (wchar_t ch : s) {
        if (ch < L'0' || ch > L'9') return def;
        const UINT d = (UINT)(ch - L'0');
        if (n > (UINT_MAX - d) / 10u) return def;
        n = n * 10u + d;
    }
    return n;
}

template <typename E, size_t N>
bool TryParseEnum(const std::wstring& v, E& out, const std::pair<const wchar_t*, E> (&tbl)[N]) {
    const std::wstring s = ToLower(Trim(v));
    for (const auto& kv : tbl) if (s == kv.first) { out = kv.second; return true; }
    return false;
}

template <typename E, size_t N>
E ParseEnum(const std::wstring& v, E def, const std::pair<const wchar_t*, E> (&tbl)[N]) {
    E out = def;
    return TryParseEnum(v, out, tbl) ? out : def;
}

} // namespace

const UINT kPollLockedMin = 10,  kPollLockedMax = 100,  kPollLockedDef = 10;
const UINT kPollIdleMin   = 30,  kPollIdleMax   = 1000, kPollIdleDef   = 120;
const UINT kHoldMin       = 1,   kHoldMax       = 3000, kHoldDef       = 400;

UINT ClampValue(UINT v, UINT lo, UINT hi, UINT def) {
    return v == 0 ? def : (v < lo ? lo : (v > hi ? hi : v));
}

bool IsValidHotkeyMods(UINT mods) { return (mods & ~kValidHotkeyMods) == 0; }

bool IsValidHotkeyVk(UINT vk) {
    return vk == 0 || (vk < 256u && vk != VK_LBUTTON && vk != VK_RBUTTON && vk != VK_MBUTTON);
}

bool IsValidGlobalToggleVk(UINT vk) {
    return vk == 0 || (IsValidHotkeyVk(vk) && vk != VK_XBUTTON1 && vk != VK_XBUTTON2);
}

Settings ParseSettings(const std::wstring& iniText) {
    static const struct { const wchar_t* k; bool Settings::* f; } kBools[] = {
        { L"enabled", &Settings::enabled }, { L"exactmatch", &Settings::exactMatch },
        { L"rememberselection", &Settings::rememberSelection }, { L"autostart", &Settings::autoStart },
        { L"startminimized", &Settings::startMinimized }, { L"closetotray", &Settings::closeToTray },
        { L"showtoast", &Settings::showToast }, { L"playsound", &Settings::playSound }
    };
    static const struct { const wchar_t* k; UINT Settings::* f; UINT lo, hi, def; } kClamps[] = {
        { L"holdms",       &Settings::holdMs,       kHoldMin,       kHoldMax,       kHoldDef },
        { L"polllockedms", &Settings::pollLockedMs, kPollLockedMin, kPollLockedMax, kPollLockedDef },
        { L"pollidlems",   &Settings::pollIdleMs,   kPollIdleMin,   kPollIdleMax,   kPollIdleDef }
    };
    static const std::pair<const wchar_t*, ThemeMode> kThemes[] = {
        { L"dark", ThemeMode::Dark }, { L"0", ThemeMode::Dark }, { L"light", ThemeMode::Light },
        { L"1", ThemeMode::Light }, { L"system", ThemeMode::System }, { L"2", ThemeMode::System }, { L"auto", ThemeMode::System }
    };
    static const std::pair<const wchar_t*, LockBoundsMode> kBounds[] = {
        { L"visible", LockBoundsMode::VisibleFrame }, { L"frame", LockBoundsMode::VisibleFrame }, { L"0", LockBoundsMode::VisibleFrame },
        { L"window",  LockBoundsMode::WholeWindow },  { L"whole", LockBoundsMode::WholeWindow },  { L"1", LockBoundsMode::WholeWindow },
        { L"client",  LockBoundsMode::ClientArea },   { L"2",     LockBoundsMode::ClientArea }
    };
    static const std::pair<const wchar_t*, LangMode> kLangs[] = {
        { L"zh", LangMode::ZhCN }, { L"zh-cn", LangMode::ZhCN }, { L"zh_cn", LangMode::ZhCN }, { L"cn", LangMode::ZhCN }, { L"0", LangMode::ZhCN },
        { L"en", LangMode::EnUS }, { L"en-us", LangMode::EnUS }, { L"en_us", LangMode::EnUS }, { L"1",  LangMode::EnUS }
    };

    Settings s;
    bool hasExplicitBounds = false;
    for (size_t pos = 0; pos <= iniText.size(); ) {
        const size_t nl = iniText.find(L'\n', pos);
        const std::wstring line = Trim(nl == std::wstring::npos ? iniText.substr(pos) : iniText.substr(pos, nl - pos));
        pos = (nl == std::wstring::npos) ? iniText.size() + 1 : nl + 1;
        if (line.empty() || line[0] == L';' || line[0] == L'#' || line[0] == L'[') continue;
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring key = ToLower(Trim(line.substr(0, eq))), val = Trim(line.substr(eq + 1));
        if (key.empty()) continue;

        bool handled = false;
        for (const auto& b : kBools)  if (key == b.k) { s.*(b.f) = ParseBool(val, s.*(b.f)); handled = true; break; }
        if (handled) continue;
        for (const auto& c : kClamps) if (key == c.k) { s.*(c.f) = ClampValue(ParseUInt(val, 0), c.lo, c.hi, c.def); handled = true; break; }
        if (handled) continue;

        if      (key == L"keywords")         s.keywords = ParseKeywordList(val);
        else if (key == L"hotkeymods")       { if (UINT m = ParseUInt(val, s.hotkeyMods);       IsValidHotkeyMods(m))     s.hotkeyMods = m; }
        else if (key == L"hotkeyvk")         { if (UINT v = ParseUInt(val, s.hotkeyVk);         IsValidHotkeyVk(v))       s.hotkeyVk = v; }
        else if (key == L"togglehotkeymods")    { if (UINT m = ParseUInt(val, s.toggleHotkeyMods);    IsValidHotkeyMods(m))     s.toggleHotkeyMods = m; }
        else if (key == L"togglehotkeyvk")      { if (UINT v = ParseUInt(val, s.toggleHotkeyVk);      IsValidGlobalToggleVk(v)) s.toggleHotkeyVk = v; }
        else if (key == L"quicklockhotkeymods") { if (UINT m = ParseUInt(val, s.quickLockHotkeyMods); IsValidHotkeyMods(m))     s.quickLockHotkeyMods = m; }
        else if (key == L"quicklockhotkeyvk")   { if (UINT v = ParseUInt(val, s.quickLockHotkeyVk);   IsValidGlobalToggleVk(v)) s.quickLockHotkeyVk = v; }
        else if (key == L"lockwholewindow") {
            bool whole = false;
            if (!hasExplicitBounds && TryParseBool(val, whole))
                s.boundsMode = whole ? LockBoundsMode::WholeWindow : LockBoundsMode::ClientArea;
        } else if (key == L"lockbounds") {
            LockBoundsMode bm = s.boundsMode;
            if (TryParseEnum(val, bm, kBounds)) {
                s.boundsMode = bm;
                hasExplicitBounds = true;
            }
        } else if (key == L"theme") s.theme = ParseEnum(val, s.theme, kThemes);
        else if (key == L"language" || key == L"lang") s.lang = ParseEnum(val, s.lang, kLangs);
    }
    if (s.toggleHotkeyVk == 0)    s.toggleHotkeyMods = 0;
    if (s.quickLockHotkeyVk == 0) s.quickLockHotkeyMods = 0;
    return s;
}

std::wstring SerializeSettings(const Settings& s) {
    static const wchar_t* kThemeStr[3]  = { L"dark", L"light", L"system" };
    static const wchar_t* kBoundsStr[3] = { L"visible", L"window", L"client" };
    std::wstring out = L"; CursorLock 配置\r\n";
    auto addS = [&](const wchar_t* k, const std::wstring& v) { out += k; out += L'='; out += v; out += L"\r\n"; };
    auto addB = [&](const wchar_t* k, bool v) { addS(k, v ? L"1" : L"0"); };
    auto addU = [&](const wchar_t* k, UINT v) { wchar_t b[24]; swprintf_s(b, 24, L"%u", v); addS(k, b); };

    const UINT tgVk   = IsValidGlobalToggleVk(s.toggleHotkeyVk) ? s.toggleHotkeyVk : 0u;
    const UINT tgMods = tgVk ? (s.toggleHotkeyMods & kValidHotkeyMods) : 0u;
    const UINT qlVk   = IsValidGlobalToggleVk(s.quickLockHotkeyVk) ? s.quickLockHotkeyVk : 0u;
    const UINT qlMods = qlVk ? (s.quickLockHotkeyMods & kValidHotkeyMods) : 0u;
    addB(L"Enabled",             s.enabled);
    addS(L"Keywords",            JoinKeywordList(s.keywords));
    addU(L"HotkeyMods",          s.hotkeyMods);
    addU(L"HotkeyVk",            s.hotkeyVk);
    addU(L"ToggleHotkeyMods",    tgMods);
    addU(L"ToggleHotkeyVk",      tgVk);
    addU(L"QuickLockHotkeyMods", qlMods);
    addU(L"QuickLockHotkeyVk",   qlVk);
    addB(L"ExactMatch",          s.exactMatch);
    addB(L"RememberSelection",   s.rememberSelection);
    addB(L"AutoStart",           s.autoStart);
    addB(L"StartMinimized",      s.startMinimized);
    addB(L"CloseToTray",         s.closeToTray);
    addB(L"ShowToast",           s.showToast);
    addB(L"PlaySound",           s.playSound);
    addB(L"LockWholeWindow",   s.boundsMode != LockBoundsMode::ClientArea);
    addS(L"LockBounds",        kBoundsStr[(UINT)s.boundsMode < 3 ? (UINT)s.boundsMode : 0]);
    addU(L"HoldMs",            s.holdMs);
    addU(L"PollLockedMs",      s.pollLockedMs);
    addU(L"PollIdleMs",        s.pollIdleMs);
    addS(L"Theme",             kThemeStr[(UINT)s.theme < 3 ? (UINT)s.theme : 0]);
    addS(L"Language",          s.lang == LangMode::EnUS ? L"en" : L"zh");
    return out;
}
