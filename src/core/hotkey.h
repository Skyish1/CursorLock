/* CursorLock - core/hotkey.h | 热键格式化、实时检测、捕获状态机与短按/长按解锁状态机 */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>

bool         IsModifierVk(UINT vk);
std::wstring VkName(UINT vk, bool english = false);
std::wstring HotkeyText(UINT mods, UINT vk, bool english = false);
bool         IsHotkeyDown(UINT mods, UINT vk);
void         SnapshotKeys(bool down[256]);

enum class HotkeySlot {
    None      = 0,
    Unlock    = 1,
    Toggle    = 2,
    QuickLock = 3
};

struct HotkeyBinding {
    UINT mods = 0;
    UINT vk   = 0;
};

bool       HotkeysConflict(UINT modsA, UINT vkA, UINT modsB, UINT vkB);
HotkeySlot FindHotkeyConflict(HotkeySlot editingSlot, UINT candMods, UINT candVk,
                              HotkeyBinding unlockHk, HotkeyBinding toggleHk, HotkeyBinding quickLockHk);

/* 纯逻辑热键捕获状态机：输入 256 键快照，支持初始按下键隔离与修饰键累积 */
class HotkeyCapture {
public:
    void Start();
    void Start(const bool initialDown[256]);
    void Cancel();
    bool Active()      const { return active_; }
    UINT PendingMods() const { return mods_; }
    UINT PendingVk()   const { return vk_; }
    bool Tick(const bool down[256], UINT& outMods, UINT& outVk);

private:
    bool active_ = false, anyPressed_ = false, ignored_[256] = {};
    UINT mods_ = 0, vk_ = 0;
};

/* 单模式自动判别解锁状态机：短按（< holdMs）松手锁回；长按（>= holdMs）保持解锁；
   latched 态点按锁回，但持续按住 >= max(holdMs, kRelockHoldOverrideMs) 时自动反悔解锁，杜绝按住解不开 */
constexpr DWORD kUnlockHoldMs         = 400;
constexpr DWORD kRelockHoldOverrideMs = 200;

class UnlockSwitch {
public:
    void  Reset();
    void  SetHoldMs(DWORD ms) { if (ms >= 1 && ms <= 3000) holdMs_ = ms; }
    DWORD HoldMs()       const { return holdMs_; }
    bool  Update(bool hotkeyDown, bool leftDown, bool foregroundIsTarget, bool cursorInTarget, DWORD nowMs);
    bool  Unlocked()     const { return unlocked_; }
    bool  Latched()      const { return latched_; }
    bool  ActivelyHeld() const { return unlocked_ && !latched_; }

private:
    bool  unlocked_ = false, latched_ = false, prevHot_ = false, prevLeft_ = false, relocking_ = false;
    DWORD pressStart_ = 0, holdMs_ = kUnlockHoldMs;
};
