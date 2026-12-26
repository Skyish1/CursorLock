/* CursorLock - core/settings.h | 配置结构、边界约束与容错 INI 解析/序列化（纯逻辑） */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

enum class ThemeMode      : UINT { Dark = 0, Light = 1, System = 2 };
enum class LockBoundsMode : UINT { VisibleFrame = 0, WholeWindow = 1, ClientArea = 2 };
enum class LangMode       : UINT { ZhCN = 0, EnUS = 1 };

struct Settings {
    bool                      enabled           = true;
    std::vector<std::wstring> keywords          = { L"crossfire" };
    UINT                      hotkeyMods        = MOD_CONTROL | MOD_ALT;
    UINT                      hotkeyVk          = 0;
    UINT                      toggleHotkeyMods    = 0;
    UINT                      toggleHotkeyVk      = 0;
    UINT                      quickLockHotkeyMods = 0;
    UINT                      quickLockHotkeyVk   = 0;
    bool                      exactMatch          = false;
    bool                      rememberSelection   = true;
    bool                      autoStart           = false;
    bool                      startMinimized      = false;
    bool                      closeToTray         = true;
    bool                      showToast           = true;
    bool                      playSound           = true;
    LockBoundsMode            boundsMode        = LockBoundsMode::VisibleFrame;
    UINT                      holdMs            = 400;
    UINT                      pollLockedMs      = 10;
    UINT                      pollIdleMs        = 120;
    ThemeMode                 theme             = ThemeMode::Dark;
    LangMode                  lang              = LangMode::ZhCN;
};

Settings     ParseSettings(const std::wstring& iniText);
std::wstring SerializeSettings(const Settings& s);

extern const UINT kPollLockedMin, kPollLockedMax, kPollLockedDef;
extern const UINT kPollIdleMin,   kPollIdleMax,   kPollIdleDef;
extern const UINT kHoldMin,       kHoldMax,       kHoldDef;
constexpr UINT    kValidHotkeyMods = MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;

UINT ClampValue(UINT v, UINT lo, UINT hi, UINT def);
bool IsValidHotkeyMods(UINT mods);
bool IsValidHotkeyVk(UINT vk);
bool IsValidGlobalToggleVk(UINT vk);

/* Explorer\StartupApproved\Run 二进制值：缺失/不足 4 字节或首字节偶数表示启用，奇数表示禁用 */
inline bool IsStartupApprovedEnabled(const uint8_t* data, size_t len) {
    return !data || len < 4 || (data[0] & 1u) == 0u;
}
