/* CursorLock - core/guidance.h | 纯逻辑状态与引导文案推导 */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <vector>

enum class UiState { Disabled, NoTarget, TargetNotRunning, Idle, Locked, TempUnlock };

enum class FeedbackEvent {
    None = 0,
    Locked,
    Unlocked,
    QuickLocked,
    QuickLockedMonitor,
    QuickUnlocked,
    Enabled,
    Disabled
};

struct GuidanceOutput {
    UiState      state = UiState::Idle;
    std::wstring text, hint;
    bool         warnHotkey = false;
};

/* 零拷贝热路径入口：按优先级推导状态、文案与热键风险警告 */
GuidanceOutput EvaluateRef(bool enabled, const std::vector<std::wstring>& targets,
                           const std::vector<std::wstring>& running, const std::wstring& foreground,
                           bool hotkeyHeld, bool unlockLatched, UINT hotkeyMods, UINT hotkeyVk,
                           bool exactMatch = false, bool english = false,
                           bool quickLocked = false, const std::wstring& quickLockLabel = L"",
                           bool windowLockable = true);

/* 状态迁移反馈分类：决定是否弹出悬浮提示 / 播放提示音（静默过滤后台状态抖动与重复解锁提示） */
FeedbackEvent ClassifyFeedbackTransition(UiState prevState, UiState nextState,
                                         bool prevQuickLock, bool nextQuickLock,
                                         bool nextQuickIsMonitor);

bool IsRiskyHotkey(UINT mods, UINT vk);
