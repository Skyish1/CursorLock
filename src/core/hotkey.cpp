/* CursorLock - core/hotkey.cpp */
#include "hotkey.h"
#include <stdio.h>
#include <string.h>

#pragma comment(lib, "user32.lib")

namespace {

UINT ModBitForVk(UINT vk) {
    switch (vk) {
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return MOD_CONTROL;
    case VK_MENU:    case VK_LMENU:    case VK_RMENU:    return MOD_ALT;
    case VK_SHIFT:   case VK_LSHIFT:   case VK_RSHIFT:   return MOD_SHIFT;
    case VK_LWIN:    case VK_RWIN:                       return MOD_WIN;
    default:                                             return 0;
    }
}

bool IsExtendedVk(UINT vk) {
    switch (vk) {
    case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END:
    case VK_PRIOR:  case VK_NEXT:   case VK_LEFT: case VK_RIGHT:
    case VK_UP:     case VK_DOWN:   case VK_NUMLOCK: case VK_DIVIDE:
    case VK_RCONTROL: case VK_RMENU: case VK_LWIN: case VK_RWIN:
    case VK_APPS:   case VK_SNAPSHOT: return true;
    default: return false;
    }
}

inline bool KeyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

} // namespace

bool IsModifierVk(UINT vk) { return ModBitForVk(vk) != 0; }

std::wstring VkName(UINT vk, bool english) {
    if (vk == VK_XBUTTON1) return english ? L"Mouse4" : L"鼠标后退键";
    if (vk == VK_XBUTTON2) return english ? L"Mouse5" : L"鼠标前进键";
    wchar_t buf[64];
    LONG lp = (LONG)(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16);
    if (IsExtendedVk(vk)) lp |= (1L << 24);
    if (GetKeyNameTextW(lp, buf, 64) > 0) return buf;
    swprintf_s(buf, 64, L"0x%02X", vk);
    return buf;
}

std::wstring HotkeyText(UINT mods, UINT vk, bool english) {
    static const struct { UINT bit; const wchar_t* name; } kMods[] = {
        { MOD_CONTROL, L"Ctrl + " }, { MOD_ALT, L"Alt + " }, { MOD_SHIFT, L"Shift + " }, { MOD_WIN, L"Win + " }
    };
    std::wstring s;
    for (const auto& m : kMods) if (mods & m.bit) s += m.name;
    if (vk) s += VkName(vk, english);
    else if (s.size() >= 3) s.erase(s.size() - 3);
    return s.empty() ? (english ? L"Not Set" : L"未设置") : s;
}

void SnapshotKeys(bool down[256]) {
    down[0] = false;
    for (int vk = 1; vk < 256; ++vk) down[vk] = KeyDown(vk);
}

bool IsHotkeyDown(UINT mods, UINT vk) {
    constexpr UINT kValidMods = MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;
    if ((mods & ~kValidMods) != 0 || vk >= 256u || (mods == 0 && vk == 0)) return false;
    if ((mods & MOD_CONTROL) && !KeyDown(VK_CONTROL)) return false;
    if ((mods & MOD_ALT)     && !KeyDown(VK_MENU))    return false;
    if ((mods & MOD_SHIFT)   && !KeyDown(VK_SHIFT))   return false;
    if ((mods & MOD_WIN)     && !(KeyDown(VK_LWIN) || KeyDown(VK_RWIN))) return false;
    return vk == 0 || KeyDown((int)vk);
}

bool HotkeysConflict(UINT modsA, UINT vkA, UINT modsB, UINT vkB) {
    constexpr UINT kValidMods = MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;
    modsA &= kValidMods;
    modsB &= kValidMods;
    if ((modsA == 0 && vkA == 0) || (modsB == 0 && vkB == 0)) return false;
    return modsA == modsB && vkA == vkB;
}

HotkeySlot FindHotkeyConflict(HotkeySlot editingSlot, UINT candMods, UINT candVk,
                              HotkeyBinding unlockHk, HotkeyBinding toggleHk, HotkeyBinding quickLockHk) {
    if (editingSlot != HotkeySlot::Unlock &&
        HotkeysConflict(candMods, candVk, unlockHk.mods, unlockHk.vk))
        return HotkeySlot::Unlock;
    if (editingSlot != HotkeySlot::Toggle && toggleHk.vk != 0 &&
        HotkeysConflict(candMods, candVk, toggleHk.mods, toggleHk.vk))
        return HotkeySlot::Toggle;
    if (editingSlot != HotkeySlot::QuickLock && quickLockHk.vk != 0 &&
        HotkeysConflict(candMods, candVk, quickLockHk.mods, quickLockHk.vk))
        return HotkeySlot::QuickLock;
    return HotkeySlot::None;
}

void HotkeyCapture::Start() {
    active_ = true; anyPressed_ = false; mods_ = 0; vk_ = 0;
    memset(ignored_, 0, sizeof(ignored_));
}

void HotkeyCapture::Start(const bool initialDown[256]) {
    Start();
    if (initialDown) memcpy(ignored_, initialDown, sizeof(ignored_));
}

void HotkeyCapture::Cancel() {
    active_ = false; anyPressed_ = false; mods_ = 0; vk_ = 0;
    memset(ignored_, 0, sizeof(ignored_));
}

bool HotkeyCapture::Tick(const bool down[256], UINT& outMods, UINT& outVk) {
    if (!active_) return false;
    UINT modsNow = 0, mainNow = 0;
    bool anyKeyDown = false;

    for (int i = 1; i < 256; ++i) {
        if (!down[i]) { ignored_[i] = false; continue; }
        if (ignored_[i] || i == VK_LBUTTON || i == VK_RBUTTON || i == VK_MBUTTON) continue;
        anyKeyDown = true;
        if (const UINT mb = ModBitForVk((UINT)i)) modsNow |= mb;
        else mainNow = (UINT)i;
    }

    if (anyKeyDown) {
        mods_ |= modsNow;
        if (mainNow != 0) vk_ = mainNow;
        anyPressed_ = true;
        return false;
    }
    if (!anyPressed_) return false;
    active_ = false;
    outMods = mods_; outVk = vk_;
    return (mods_ != 0 || vk_ != 0);
}

void UnlockSwitch::Reset() {
    unlocked_ = latched_ = prevHot_ = prevLeft_ = relocking_ = false;
    pressStart_ = 0;
}

bool UnlockSwitch::Update(bool hotkeyDown, bool leftDown, bool foregroundIsTarget, bool cursorInTarget, DWORD nowMs) {
    if (!foregroundIsTarget) { Reset(); return false; }

    const bool hotEdge  = hotkeyDown && !prevHot_;
    const bool hotTail  = !hotkeyDown && prevHot_;
    const bool leftEdge = leftDown && !prevLeft_;

    if (hotEdge) {
        pressStart_ = nowMs;
        if (latched_) {
            unlocked_  = false;
            latched_   = false;
            relocking_ = true;
        } else {
            unlocked_  = true;
            latched_   = false;
            relocking_ = false;
        }
    } else if (hotkeyDown && relocking_) {
        const DWORD overrideMs = holdMs_ > kRelockHoldOverrideMs ? holdMs_ : kRelockHoldOverrideMs;
        if ((DWORD)(nowMs - pressStart_) >= overrideMs) {
            relocking_ = false;
            unlocked_  = true;
            latched_   = false;
        }
    } else if (hotTail) {
        if (relocking_) {
            relocking_ = false;
        } else if (unlocked_ && !latched_) {
            if ((DWORD)(nowMs - pressStart_) >= holdMs_) latched_ = true;
            else unlocked_ = false;
        }
    }

    if (latched_ && leftEdge && cursorInTarget) { latched_ = false; unlocked_ = false; }
    prevHot_ = hotkeyDown; prevLeft_ = leftDown;
    return unlocked_;
}
