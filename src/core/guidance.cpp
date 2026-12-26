/* CursorLock - core/guidance.cpp */
#include "guidance.h"
#include "keyword.h"

namespace {
std::wstring TargetNamesBrief(const std::vector<std::wstring>& targets, bool en) {
    if (targets.empty()) return L"";
    if (targets.size() == 1) return targets[0];
    std::wstring s = targets[0] + (en ? L", " : L"、") + targets[1];
    if (targets.size() > 2) s += en ? L", etc." : L"等";
    return s;
}
} // namespace

bool IsRiskyHotkey(UINT mods, UINT vk) {
    return mods == 0 && vk != 0 && vk != VK_XBUTTON1 && vk != VK_XBUTTON2;
}

GuidanceOutput EvaluateRef(bool enabled, const std::vector<std::wstring>& targets,
                           const std::vector<std::wstring>& running, const std::wstring& foreground,
                           bool hotkeyHeld, bool unlockLatched, UINT hotkeyMods, UINT hotkeyVk,
                           bool exactMatch, bool en,
                           bool quickLocked, const std::wstring& quickLockLabel, bool windowLockable) {
    GuidanceOutput out;
    out.warnHotkey = IsRiskyHotkey(hotkeyMods, hotkeyVk);

    if (quickLocked) {
        if (hotkeyHeld) {
            out.state = UiState::TempUnlock;
            if (unlockLatched) {
                out.text = en ? L"Unlocked · Press hotkey or click window to relock" : L"已解锁　·　再按热键或在窗口里点一下即锁回";
                out.hint = en ? L"Hold-unlock latched; press Quick-Lock again to exit" : L"长按解锁已保持；再次按快速锁定热键可退出";
            } else {
                out.text = en ? L"Unlocked · Quick-Lock" : L"临时解锁中　·　快速锁定";
                if (!quickLockLabel.empty()) out.text += (en ? L": " : L"：") + quickLockLabel;
            }
            return out;
        }
        if (!windowLockable) {
            out.state = UiState::Idle;
            out.text  = en ? L"Idle" : L"待机";
            if (!foreground.empty()) out.text += (en ? L" · Active: " : L"　·　前台：") + foreground;
            return out;
        }
        out.state = UiState::Locked;
        out.text  = en ? L"Locked · Quick-Lock" : L"已锁定　·　快速锁定";
        if (!quickLockLabel.empty()) out.text += (en ? L": " : L"：") + quickLockLabel;
        return out;
    }

    if (!enabled) {
        out.state = UiState::Disabled;
        out.text  = en ? L"Disabled" : L"已停用";
        return out;
    }
    if (targets.empty()) {
        out.state = UiState::NoTarget;
        out.text  = en ? L"No target · Locking inactive" : L"未选择目标 · 工具不会生效";
        out.hint  = en ? L"Check an app below or click + Add App…" : L"勾选你要锁定的程序（或点添加程序文件）";
        return out;
    }

    const bool fgMatch = NameMatchesAny(foreground, targets, exactMatch);
    bool anyRunning = fgMatch;
    for (size_t i = 0; !anyRunning && i < running.size(); ++i)
        anyRunning = NameMatchesAny(running[i], targets, exactMatch);

    if (!anyRunning) {
        out.state = UiState::TargetNotRunning;
        const std::wstring brief = TargetNamesBrief(targets, en);
        out.text  = en ? (brief + L" selected, not running") : (L"已选 " + brief + L"，但它没在运行");
        out.hint  = en ? L"Launch and focus the game to auto-lock" : L"启动游戏后切到前台，就会自动锁定";
        return out;
    }
    if (!fgMatch) {
        out.state = UiState::Idle;
        out.text  = en ? L"Idle" : L"待机";
        if (!foreground.empty()) out.text += (en ? L" · Active: " : L"　·　前台：") + foreground;
        return out;
    }
    if (hotkeyHeld) {
        out.state = UiState::TempUnlock;
        if (unlockLatched) {
            out.text = en ? L"Unlocked · Press hotkey or click game to relock" : L"已解锁　·　再按热键或在窗口里点一下即锁回";
            out.hint = en ? L"Hold-unlock latched; refocusing game relocks" : L"长按解锁已保持；切出游戏再回来会自动锁回";
        } else {
            out.text = (en ? L"Unlocked · Active: " : L"临时解锁中　·　前台：") + foreground;
        }
        return out;
    }
    if (!windowLockable) {
        out.state = UiState::Idle;
        out.text  = en ? L"Idle" : L"待机";
        if (!foreground.empty()) out.text += (en ? L" · Active: " : L"　·　前台：") + foreground;
        return out;
    }

    out.state = UiState::Locked;
    out.text  = en ? L"Locked" : L"已锁定";
    if (!foreground.empty()) out.text += (en ? L" · Active: " : L"　·　前台：") + foreground;
    return out;
}

FeedbackEvent ClassifyFeedbackTransition(UiState prevState, UiState nextState,
                                         bool prevQuickLock, bool nextQuickLock,
                                         bool nextQuickIsMonitor) {
    if (!prevQuickLock && nextQuickLock) {
        if (nextState == UiState::Locked)
            return nextQuickIsMonitor ? FeedbackEvent::QuickLockedMonitor : FeedbackEvent::QuickLocked;
        return FeedbackEvent::None;
    }
    if (prevQuickLock && !nextQuickLock) {
        if (nextState == UiState::Disabled) return FeedbackEvent::Disabled;
        if (nextState == UiState::Locked)   return FeedbackEvent::None;
        return FeedbackEvent::QuickUnlocked;
    }
    if (prevState == nextState) return FeedbackEvent::None;

    if (nextState == UiState::Disabled) return FeedbackEvent::Disabled;
    if (prevState == UiState::Disabled) {
        return nextState == UiState::Locked ? FeedbackEvent::Locked : FeedbackEvent::Enabled;
    }

    if (nextState == UiState::Locked) {
        if (nextQuickLock)
            return nextQuickIsMonitor ? FeedbackEvent::QuickLockedMonitor : FeedbackEvent::QuickLocked;
        return FeedbackEvent::Locked;
    }

    if (prevState == UiState::Locked) return FeedbackEvent::Unlocked;
    return FeedbackEvent::None;
}
