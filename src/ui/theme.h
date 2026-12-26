/* CursorLock - ui/theme.h | Apple × Monochrome 深/浅双主题色板 (WCAG AA >= 4.5:1) */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../core/settings.h"
#include <windows.h>
#include <stdint.h>

namespace theme {
constexpr COLORREF ToColorRef(uint32_t c) { return RGB((c >> 16) & 255u, (c >> 8) & 255u, c & 255u); }
constexpr COLORREF AppIconAmber = RGB(232,180,74), TrayOk = RGB(48,209,88), TrayIdle = RGB(142,142,147), TrayWarn = RGB(255,159,10), TrayOff = RGB(255,69,58);

struct Palette {
    bool isDark;
    uint32_t canvas, card, cardElev, cardHover, cardPress, cardBorder, topHi, divider;
    uint32_t segTrack, segThumb, segBorder, txt1, txt2, txt3;
    uint32_t priBg, priHov, priPrs, priFg, secBg, secHov, secPrs, secBorder;
    uint32_t accent, focus, swOn, swOff, swKnob, capTop, capBot, capBorder, capSh;
    uint32_t stDot[4], stFg[4], stBg[4], scrollThumb; /* 0:Ok 1:Warn 2:Off 3:Idle */
};

inline const Palette& GetPalette(bool dark) {
    static const Palette kDark = {
        true,
        0xFF0A0A0C, 0xFF141417, 0xFF1B1B1F, 0xFF222228, 0xFF2A2A32, 0xFF26262C, 0x12FFFFFF, 0xFF202026,
        0xFF18181C, 0xFF2A2A30, 0x1CFFFFFF, 0xFFF5F5F7, 0xFF98989D, 0xFF7C7C84,
        0xFFF5F5F7, 0xFFFFFFFF, 0xFFDADAE0, 0xFF0C0C0E, 0xFF18181C, 0xFF222228, 0xFF2C2C34, 0xFF2C2C34,
        0xFF0A84FF, 0xFF409CFF, 0xFF30D158, 0xFF34343C, 0xFFFFFFFF, 0xFF222228, 0xFF18181C, 0xFF363640, 0x6E000000,
        { 0xFF30D158, 0xFFFF9F0A, 0xFFFF453A, 0xFF8E8E93 },
        { 0xFF4ADE80, 0xFFFFB340, 0xFFFF6961, 0xFFAEAEB2 },
        { 0x2230D158, 0x22FF9F0A, 0x22FF453A, 0x248E8E93 }, 0x60A0A0AA
    };
    static const Palette kLight = {
        false,
        0xFFF5F5F7, 0xFFFFFFFF, 0xFFEEEEF3, 0xFFF3F3F7, 0xFFE8E8EE, 0xFFE3E3E8, 0xA0FFFFFF, 0xFFECECF1,
        0xFFE8E8ED, 0xFFFFFFFF, 0x18000000, 0xFF1D1D1F, 0xFF5E5E66, 0xFF6E6E73,
        0xFF1D1D1F, 0xFF343438, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFF5F5F8, 0xFFEBEBF0, 0xFFDADAE0,
        0xFF0071E3, 0xFF0071E3, 0xFF34C759, 0xFFD1D1D6, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFF4F4F8, 0xFFD4D4DB, 0x1A000000,
        { 0xFF28A745, 0xFFF59E0B, 0xFFE53935, 0xFF8E8E93 },
        { 0xFF1B7F3A, 0xFF9A5B00, 0xFFC62828, 0xFF5E5E66 },
        { 0xFFEAF7EE, 0xFFFFF4E0, 0xFFFDECEC, 0xFFEFEFF4 }, 0x6E8C8C96
    };
    return dark ? kDark : kLight;
}

inline bool ResolveDarkMode(ThemeMode mode) {
    if (mode != ThemeMode::System) return mode == ThemeMode::Dark;
    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hk) != ERROR_SUCCESS) return true;
    DWORD v = 0, sz = sizeof(v), tp = 0;
    const LONG rc = RegQueryValueExW(hk, L"AppsUseLightTheme", nullptr, &tp, (BYTE*)&v, &sz);
    RegCloseKey(hk);
    return !(rc == ERROR_SUCCESS && tp == REG_DWORD && v != 0);
}
} // namespace theme
