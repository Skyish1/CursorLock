/* CursorLock - ui/config_io.cpp | 多编码容错原子持久化 + %APPDATA% 默认/便携/自定义目录 + HKCU Run 跨副本保护 */
#include "config_io.h"
#include "../core/text.h"
#include <limits.h>
#pragma comment(lib, "advapi32.lib")

namespace {
constexpr const wchar_t *kRunKey     = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t *kApproveKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr const wchar_t *kRunVal     = L"CursorLock";
constexpr const wchar_t *kIniName    = L"CursorLock.ini";
constexpr const wchar_t *kPtrName    = L"config_path.txt";

bool IsAsciiAlpha(wchar_t c) { return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z'); }

std::wstring JoinPath(const std::wstring& dir, const wchar_t* file) {
    const std::wstring d = NormalizeConfigDir(dir);
    if (d.empty()) return file ? std::wstring(file) : std::wstring();
    if (!file || !file[0]) return d;
    return d.back() == L'\\' ? (d + file) : (d + L"\\" + file);
}

bool IsRegularFile(const std::wstring& path) {
    if (path.empty()) return false;
    const DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool IsExistingDirectory(const std::wstring& dir) {
    if (dir.empty()) return false;
    const DWORD attr = GetFileAttributesW(dir.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool CreateDirectoryChain(const std::wstring& dir) {
    const std::wstring d = NormalizeConfigDir(dir);
    if (d.empty()) return false;
    const DWORD curAttr = GetFileAttributesW(d.c_str());
    if (curAttr != INVALID_FILE_ATTRIBUTES) return (curAttr & FILE_ATTRIBUTE_DIRECTORY) != 0;

    size_t start = 0;
    if (d.size() >= 3 && IsAsciiAlpha(d[0]) && d[1] == L':' && d[2] == L'\\') {
        start = 3;
    } else if (d.size() >= 2 && d[0] == L'\\' && d[1] == L'\\') {
        const size_t srvEnd = d.find(L'\\', 2);
        if (srvEnd == std::wstring::npos) return false;
        const size_t shEnd = d.find(L'\\', srvEnd + 1);
        start = (shEnd == std::wstring::npos) ? d.size() : (shEnd + 1);
    }

    for (size_t pos = d.find(L'\\', start); pos != std::wstring::npos; pos = d.find(L'\\', pos + 1)) {
        if (pos > start) {
            const std::wstring sub = d.substr(0, pos);
            CreateDirectoryW(sub.c_str(), nullptr);
        }
    }
    CreateDirectoryW(d.c_str(), nullptr);
    return IsExistingDirectory(d);
}

bool ProbeWritableDir(const std::wstring& dir) {
    const std::wstring d = NormalizeConfigDir(dir);
    if (!IsExistingDirectory(d)) return false;
    HANDLE probe = CreateFileW(JoinPath(d, L".cursorlock_probe.tmp").c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (probe == INVALID_HANDLE_VALUE) return false;
    CloseHandle(probe);
    return true;
}

std::wstring ExtractRunExePath(const std::wstring& raw) {
    const std::wstring s = Trim(raw);
    if (s.empty()) return L"";
    if (s.front() == L'"') {
        const size_t endQ = s.find(L'"', 1);
        return endQ == std::wstring::npos ? s.substr(1) : s.substr(1, endQ - 1);
    }
    return s;
}

std::wstring DecodeMultiByte(const char* data, size_t len, UINT cp, DWORD flags) {
    if (!data || len == 0 || len > (size_t)INT_MAX) return L"";
    const int wl = MultiByteToWideChar(cp, flags, data, (int)len, nullptr, 0);
    if (wl <= 0) return L"";
    std::wstring out((size_t)wl, L'\0');
    return MultiByteToWideChar(cp, flags, data, (int)len, &out[0], wl) > 0 ? out : L"";
}

std::wstring ReadFileUtf8(const std::wstring& path, bool& ok) {
    ok = false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"";
    LARGE_INTEGER sz = {};
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart < 0 || sz.QuadPart > 1024 * 1024) { CloseHandle(f); return L""; }
    if (!sz.QuadPart) { CloseHandle(f); ok = true; return L""; }
    std::string buf((size_t)sz.QuadPart, '\0'); DWORD got = 0;
    const BOOL r = ReadFile(f, &buf[0], (DWORD)buf.size(), &got, nullptr);
    CloseHandle(f);
    if (!r) return L"";
    ok = true;
    buf.resize((size_t)got);
    return DecodeConfigBytes(buf);
}

bool WriteFileUtf8Atomic(const std::wstring& path, const std::wstring& text) {
    if (path.empty()) return false;
    const size_t sl = path.find_last_of(L"\\/");
    if (sl != std::wstring::npos && sl > 0) {
        const std::wstring parent = path.substr(0, sl);
        if (!CreateDirectoryChain(parent)) return false;
    }
    std::string buf;
    if (!text.empty()) {
        int len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
        if (len <= 0) return false;
        buf.resize((size_t)len);
        if (WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &buf[0], len, nullptr, nullptr) <= 0) return false;
    }
    const std::wstring tmp = path + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    const bool ok = buf.empty() || (WriteFile(f, buf.data(), (DWORD)buf.size(), &wrote, nullptr) && wrote == (DWORD)buf.size());
    CloseHandle(f);
    if (ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp.c_str()); return false;
}
} // namespace

std::wstring DecodeConfigBytes(const std::string& raw) {
    if (raw.empty()) return L"";
    if (raw.size() >= 2 && (BYTE)raw[0] == 0xFF && (BYTE)raw[1] == 0xFE) {
        const size_t n = (raw.size() - 2) / 2;
        std::wstring out(n, L'\0');
        for (size_t i = 0; i < n; ++i) {
            const uint16_t lo = (BYTE)raw[2 + i * 2];
            const uint16_t hi = (BYTE)raw[2 + i * 2 + 1];
            out[i] = (wchar_t)(lo | (hi << 8));
        }
        return out;
    }
    if (raw.size() >= 2 && (BYTE)raw[0] == 0xFE && (BYTE)raw[1] == 0xFF) {
        const size_t n = (raw.size() - 2) / 2;
        std::wstring out(n, L'\0');
        for (size_t i = 0; i < n; ++i) {
            const uint16_t hi = (BYTE)raw[2 + i * 2];
            const uint16_t lo = (BYTE)raw[2 + i * 2 + 1];
            out[i] = (wchar_t)(lo | (hi << 8));
        }
        return out;
    }
    const bool hasUtf8Bom = raw.size() >= 3 && (BYTE)raw[0] == 0xEF && (BYTE)raw[1] == 0xBB && (BYTE)raw[2] == 0xBF;
    const size_t off = hasUtf8Bom ? 3u : 0u;
    if (off >= raw.size()) return L"";
    const char* data = raw.data() + off;
    const size_t len = raw.size() - off;
    std::wstring out = DecodeMultiByte(data, len, CP_UTF8, MB_ERR_INVALID_CHARS);
    if (!out.empty()) return out;
    return DecodeMultiByte(data, len, hasUtf8Bom ? CP_UTF8 : CP_ACP, 0);
}

std::wstring NormalizeConfigDir(const std::wstring& dir) {
    std::wstring s = Trim(dir);
    if (s.size() >= 2 && s.front() == L'"' && s.back() == L'"') s = Trim(s.substr(1, s.size() - 2));
    if (s.empty()) return L"";
    for (wchar_t& ch : s) if (ch == L'/') ch = L'\\';

    const bool isUnc = s.size() >= 2 && s[0] == L'\\' && s[1] == L'\\';
    std::wstring out;
    out.reserve(s.size() + 1);
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\\' && !out.empty() && out.back() == L'\\') {
            if (isUnc && out.size() == 1) out.push_back(L'\\');
            continue;
        }
        out.push_back(s[i]);
    }
    if (out.size() == 2 && IsAsciiAlpha(out[0]) && out[1] == L':') {
        out.push_back(L'\\');
        return out;
    }
    while (out.size() > 1 && out.back() == L'\\') {
        if (out.size() == 3 && IsAsciiAlpha(out[0]) && out[1] == L':') break;
        if (isUnc && out.size() == 2) break;
        out.pop_back();
    }
    return out;
}

bool PathsEqualIgnoreCase(const std::wstring& a, const std::wstring& b) {
    return ToLower(NormalizeConfigDir(a)) == ToLower(NormalizeConfigDir(b));
}

std::wstring GetDefaultConfigDir() {
    wchar_t ad[MAX_PATH * 2] = {};
    const DWORD n = GetEnvironmentVariableW(L"APPDATA", ad, MAX_PATH * 2);
    if (n == 0 || n >= MAX_PATH * 2) return L"";
    return JoinPath(ad, L"CursorLock");
}

std::wstring GetConfigPointerPath(const std::wstring& appDataDir) {
    const std::wstring d = NormalizeConfigDir(appDataDir);
    return d.empty() ? L"" : JoinPath(d, kPtrName);
}

bool EnsureWritableDir(const std::wstring& dir) {
    const std::wstring d = NormalizeConfigDir(dir);
    if (d.empty() || !CreateDirectoryChain(d)) return false;
    return ProbeWritableDir(d);
}

bool ConfigFileExistsInDir(const std::wstring& dir) {
    const std::wstring d = NormalizeConfigDir(dir);
    return !d.empty() && IsRegularFile(JoinPath(d, kIniName));
}

bool MigrateConfigIfNeeded(const std::wstring& srcPortableIni, const std::wstring& dstAppDataIni) {
    if (srcPortableIni.empty() || dstAppDataIni.empty()) return false;
    if (PathsEqualIgnoreCase(srcPortableIni, dstAppDataIni)) return false;
    if (GetFileAttributesW(dstAppDataIni.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    if (!IsRegularFile(srcPortableIni)) return false;
    return CopyFileW(srcPortableIni.c_str(), dstAppDataIni.c_str(), TRUE) != FALSE;
}

ConfigLocation ResolveConfigLocation(const std::wstring& exeDir, const std::wstring& appDataDir) {
    const std::wstring nExe        = NormalizeConfigDir(exeDir);
    const std::wstring nApp        = NormalizeConfigDir(appDataDir);
    const std::wstring portableIni = JoinPath(nExe, kIniName);

    /* 1. 便携模式：同目录已存在 CursorLock.ini 且目录可写（未存在时绝不触碰 exeDir） */
    if (!nExe.empty() && (nApp.empty() || !PathsEqualIgnoreCase(nExe, nApp)) &&
        IsRegularFile(portableIni) && ProbeWritableDir(nExe)) {
        return { portableIni, nExe, ConfigPathKind::Portable };
    }

    /* 2. 自定义目录指针：%APPDATA%\CursorLock\config_path.txt（目标已删或不可写时平滑回落默认） */
    if (!nApp.empty()) {
        bool ok = false;
        const std::wstring rawPtr = ReadFileUtf8(GetConfigPointerPath(nApp), ok);
        if (ok) {
            const size_t nl = rawPtr.find_first_of(L"\r\n");
            const std::wstring customDir = NormalizeConfigDir(nl == std::wstring::npos ? rawPtr : rawPtr.substr(0, nl));
            if (!customDir.empty() && ProbeWritableDir(customDir)) {
                const ConfigPathKind kind = PathsEqualIgnoreCase(customDir, nApp) ? ConfigPathKind::DefaultAppData
                                          : (!nExe.empty() && PathsEqualIgnoreCase(customDir, nExe)) ? ConfigPathKind::Portable
                                          : ConfigPathKind::Custom;
                return { JoinPath(customDir, kIniName), customDir, kind };
            }
        }
    }

    /* 3. 默认 %APPDATA%\CursorLock（桌面/下载目录零残留；若只读 exeDir 已有 INI 则一次性迁入） */
    if (!nApp.empty() && EnsureWritableDir(nApp)) {
        const std::wstring appIni = JoinPath(nApp, kIniName);
        if (!nExe.empty() && IsRegularFile(portableIni)) MigrateConfigIfNeeded(portableIni, appIni);
        return { appIni, nApp, ConfigPathKind::DefaultAppData };
    }

    /* 4. 兜底：回退同目录 */
    return { portableIni, nExe, ConfigPathKind::Portable };
}

ConfigLocation ResolveConfigLocation(const std::wstring& exeDir) {
    return ResolveConfigLocation(exeDir, GetDefaultConfigDir());
}

std::wstring ResolveConfigPath(const std::wstring& exeDir) {
    return ResolveConfigLocation(exeDir).iniPath;
}

bool SaveConfigPointer(const std::wstring& appDataDir, const std::wstring& customDir) {
    const std::wstring ptrPath = GetConfigPointerPath(appDataDir);
    if (ptrPath.empty()) return false;
    const std::wstring nCustom = NormalizeConfigDir(customDir);
    if (nCustom.empty()) {
        if (DeleteFileW(ptrPath.c_str()) != FALSE) return true;
        const DWORD err = GetLastError();
        return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
    }
    return WriteFileUtf8Atomic(ptrPath, nCustom + L"\r\n");
}

SwitchConfigDirResult SwitchConfigDirectory(const std::wstring& exeDir, const std::wstring& appDataDir,
                                            const std::wstring& currentIniPath, const std::wstring& targetDir,
                                            bool loadIfTargetExists, const Settings& currentSettings,
                                            Settings& outSettings) {
    SwitchConfigDirResult res;
    const std::wstring nExe    = NormalizeConfigDir(exeDir);
    const std::wstring nApp    = NormalizeConfigDir(appDataDir);
    const std::wstring nCurIni = NormalizeConfigDir(currentIniPath);
    const std::wstring nTarget = NormalizeConfigDir(targetDir);
    const std::wstring effDir  = nTarget.empty() ? nApp : nTarget;
    if (effDir.empty() || !EnsureWritableDir(effDir)) return res;

    const std::wstring targetIni = JoinPath(effDir, kIniName);
    const bool isDefault  = !nApp.empty() && PathsEqualIgnoreCase(effDir, nApp);
    const bool isPortable = !isDefault && !nExe.empty() && PathsEqualIgnoreCase(effDir, nExe);
    const ConfigPathKind kind = isDefault  ? ConfigPathKind::DefaultAppData
                              : isPortable ? ConfigPathKind::Portable
                                           : ConfigPathKind::Custom;
    res.loc = { targetIni, effDir, kind };

    if (!nCurIni.empty() && PathsEqualIgnoreCase(targetIni, nCurIni)) {
        if (kind == ConfigPathKind::Custom) {
            if (nApp.empty() || !SaveConfigPointer(nApp, effDir)) return {};
        } else if (!nApp.empty() && !SaveConfigPointer(nApp, L"")) {
            return {};
        }
        outSettings = currentSettings;
        res.ok = true;
        res.loadedExisting = false;
        return res;
    }

    if (IsRegularFile(targetIni) && loadIfTargetExists) {
        outSettings = LoadSettingsFromFile(targetIni);
        res.loadedExisting = true;
    } else {
        if (!SaveSettingsToFile(targetIni, currentSettings)) return {};
        outSettings = currentSettings;
        res.loadedExisting = false;
    }

    if (kind == ConfigPathKind::Custom) {
        if (nApp.empty() || !SaveConfigPointer(nApp, effDir)) return {};
    } else if (!nApp.empty() && !SaveConfigPointer(nApp, L"")) {
        return {};
    }

    const std::wstring portableIni = nExe.empty() ? L"" : JoinPath(nExe, kIniName);
    if (!portableIni.empty() && !nCurIni.empty() &&
        PathsEqualIgnoreCase(nCurIni, portableIni) && !isPortable) {
        DeleteFileW(portableIni.c_str());
    }

    res.ok = true;
    return res;
}

Settings LoadSettingsFromFile(const std::wstring& iniPath) {
    bool ok = false; const std::wstring txt = ReadFileUtf8(iniPath, ok);
    Settings s;
    if (ok) s = ParseSettings(txt);
    else    s.lang = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE ? LangMode::ZhCN : LangMode::EnUS;
    if (!s.rememberSelection) s.keywords.clear();
    return s;
}

bool SaveSettingsToFile(const std::wstring& iniPath, const Settings& cfg) {
    Settings copy = cfg;
    if (!copy.rememberSelection) copy.keywords.clear();
    return WriteFileUtf8Atomic(iniPath, SerializeSettings(copy));
}

bool AutoStartIsOn() {
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    DWORD cb = 0, tp = 0; LONG r = RegQueryValueExW(k, kRunVal, nullptr, &tp, nullptr, &cb);
    RegCloseKey(k);
    if (!(r == ERROR_SUCCESS && (tp == REG_SZ || tp == REG_EXPAND_SZ) && cb > sizeof(wchar_t))) return false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kApproveKey, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        uint8_t buf[32] = {}; cb = sizeof(buf); tp = 0;
        r = RegQueryValueExW(k, kRunVal, nullptr, &tp, buf, &cb);
        RegCloseKey(k);
        if (r == ERROR_SUCCESS && tp == REG_BINARY) return IsStartupApprovedEnabled(buf, cb);
    }
    return true;
}

std::wstring AutoStartQueryPath() {
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &k) != ERROR_SUCCESS) return L"";
    DWORD cb = 0, tp = 0;
    LONG r = RegQueryValueExW(k, kRunVal, nullptr, &tp, nullptr, &cb);
    if (!(r == ERROR_SUCCESS && (tp == REG_SZ || tp == REG_EXPAND_SZ) && cb >= sizeof(wchar_t) && cb <= 32768u)) {
        RegCloseKey(k);
        return L"";
    }
    std::wstring buf((cb + sizeof(wchar_t) - 1) / sizeof(wchar_t), L'\0');
    r = RegQueryValueExW(k, kRunVal, nullptr, &tp, reinterpret_cast<LPBYTE>(&buf[0]), &cb);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) return L"";
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    std::wstring path = ExtractRunExePath(buf);
    if (tp == REG_EXPAND_SZ && path.find(L'%') != std::wstring::npos) {
        wchar_t exp[4096] = {};
        const DWORD n = ExpandEnvironmentStringsW(path.c_str(), exp, 4096);
        if (n > 0 && n < 4096) path = exp;
    }
    return path;
}

AutoStartSyncPlan PlanAutoStartSync(bool regEnabled, const std::wstring& regPath, bool regTargetExists,
                                    const std::wstring& currentExePath, bool cfgAutoStart) {
    AutoStartSyncPlan plan;
    if (!regEnabled) {
        plan.effectiveAutoStart = false;
        plan.saveConfig         = cfgAutoStart;
        plan.repairRegistryPath = false;
        return plan;
    }
    const std::wstring nReg = NormalizeConfigDir(regPath);
    const std::wstring nCur = NormalizeConfigDir(currentExePath);
    if (!nReg.empty() && !nCur.empty() && PathsEqualIgnoreCase(nReg, nCur)) {
        plan.effectiveAutoStart = true;
        plan.saveConfig         = !cfgAutoStart;
        plan.repairRegistryPath = false;
        return plan;
    }
    if (regTargetExists) {
        plan.effectiveAutoStart = false;
        plan.saveConfig         = false;
        plan.repairRegistryPath = false;
        return plan;
    }
    plan.effectiveAutoStart = true;
    plan.saveConfig         = !cfgAutoStart;
    plan.repairRegistryPath = !nCur.empty();
    return plan;
}

bool AutoStartSet(const std::wstring& exePath, bool on) {
    if (on && exePath.empty()) return false;
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    LONG r = ERROR_SUCCESS;
    if (on) {
        std::wstring val = L"\"" + exePath + L"\"";
        r = RegSetValueExW(k, kRunVal, 0, REG_SZ, (const BYTE*)val.c_str(), (DWORD)((val.size() + 1) * sizeof(wchar_t)));
    } else r = RegDeleteValueW(k, kRunVal);
    RegCloseKey(k);
    const bool ok = (r == ERROR_SUCCESS || (!on && r == ERROR_FILE_NOT_FOUND));
    if (ok && RegOpenKeyExW(HKEY_CURRENT_USER, kApproveKey, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        if (on) {
            static const BYTE kEnabled[12] = { 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
            RegSetValueExW(k, kRunVal, 0, REG_BINARY, kEnabled, sizeof(kEnabled));
        } else {
            RegDeleteValueW(k, kRunVal);
        }
        RegCloseKey(k);
    }
    return ok;
}
