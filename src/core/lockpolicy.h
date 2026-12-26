/* CursorLock - core/lockpolicy.h | 光标裁剪防拽、最小可锁窗口保护、焦点宽限与重贴节流策略（纯逻辑） */
#pragma once

struct ClipRect {
    long left   = 0;
    long top    = 0;
    long right  = 0;
    long bottom = 0;

    long Width()  const { return right - left; }
    long Height() const { return bottom - top; }
    bool Valid()  const { return right > left && bottom > top; }
    bool operator==(const ClipRect& o) const {
        return left == o.left && top == o.top && right == o.right && bottom == o.bottom;
    }
    bool operator!=(const ClipRect& o) const { return !(*this == o); }
};

/* 自动锁定最小窗口尺寸门槛：跳过 CF 等游戏启动期的初始化小框/启动页/隐藏窗，不误伤 640x480+ 游戏与常规窗口 */
constexpr long          kMinAutoLockWidth   = 480;
constexpr long          kMinAutoLockHeight  = 360;
/* 手动快速锁定放宽门槛：允许锁定较小工具窗，仍过滤 0x0/图标/极小幽灵窗 */
constexpr long          kMinQuickLockWidth  = 160;
constexpr long          kMinQuickLockHeight = 120;
/* 瞬态前台闪烁宽限（统一供 UnlockSwitch 与 ClipCursor 共享，杜绝状态撕裂） */
constexpr unsigned long kFgLeaveGraceMs     = 150ul;

/* 按住鼠标键且光标在非客户区（标题栏/边框）时跳过本轮，避免拖窗时被 ClipCursor 拽跑 */
inline bool ShouldApplyClip(bool mouseButtonHeld, bool cursorOnWindowFrame) {
    return !(mouseButtonHeld && cursorOnWindowFrame);
}

/* 活跃态输入采样间隔上限钳制为 10 ms（~100 Hz），即使调大 PollLockedMs 防边框抖动也不漏采按键/左键 */
inline unsigned int ComputeActivePollMs(unsigned int pollLockedMs) {
    constexpr unsigned int kInputSampleCapMs = 10u;
    return (pollLockedMs == 0u || pollLockedMs > kInputSampleCapMs) ? kInputSampleCapMs : pollLockedMs;
}

/* 首次进入锁定零延迟立即贴框，持续锁定态按 PollLockedMs 节流（兼容 DWORD 溢出回绕） */
inline bool ShouldReapplyClipTick(bool wasLocked, unsigned long nowMs,
                                  unsigned long lastClipMs, unsigned long clipIntervalMs) {
    return !wasLocked || (unsigned long)(nowMs - lastClipMs) >= clipIntervalMs;
}

/* 窗口尺寸/位置/目标句柄发生变化时绕过节流立即重贴（消除 CF 启动扩窗后的延迟贴框） */
inline bool ShouldReapplyClipTick(bool wasLocked, bool boundsOrTargetChanged, unsigned long nowMs,
                                  unsigned long lastClipMs, unsigned long clipIntervalMs) {
    return !wasLocked || boundsOrTargetChanged || (unsigned long)(nowMs - lastClipMs) >= clipIntervalMs;
}

/* 判断目标矩形是否适合锁定：非倒置 + 达到最小尺寸 + 与虚拟屏幕交集亦达到最小尺寸（过滤 -32000 离屏窗） */
inline bool IsLockableWindowRect(const ClipRect& r, const ClipRect& virtualScreen,
                                 long minW = kMinAutoLockWidth, long minH = kMinAutoLockHeight) {
    if (minW < 1) minW = 1;
    if (minH < 1) minH = 1;
    if (!r.Valid() || r.Width() < minW || r.Height() < minH) return false;
    if (virtualScreen.Valid()) {
        const long il = r.left   > virtualScreen.left   ? r.left   : virtualScreen.left;
        const long it = r.top    > virtualScreen.top    ? r.top    : virtualScreen.top;
        const long ir = r.right  < virtualScreen.right  ? r.right  : virtualScreen.right;
        const long ib = r.bottom < virtualScreen.bottom ? r.bottom : virtualScreen.bottom;
        if (ir <= il || ib <= it || (ir - il) < minW || (ib - it) < minH) return false;
    }
    return true;
}

/* 检测当前系统 ClipCursor 是否严格窄于虚拟桌面（用于 TempUnlock 期间按需对抗游戏重贴 ClipCursor） */
inline bool IsClipRectRestricted(const ClipRect& curClip, const ClipRect& virtualScreen) {
    if (!curClip.Valid() || !virtualScreen.Valid()) return false;
    return curClip.left > virtualScreen.left || curClip.top > virtualScreen.top ||
           curClip.right < virtualScreen.right || curClip.bottom < virtualScreen.bottom;
}

/* 前台离开瞬态宽限跟踪器：同步约束 UnlockSwitch 生命周期、ClipCursor 释放与 IDT_POLL 活跃状态 */
struct FgGraceResult {
    bool effectiveTarget = false;
    bool leftLong        = false;
};

class FgGraceTracker {
public:
    void Reset() {
        wasTarget_ = false;
        leaving_   = false;
        leftSince_ = 0;
    }

    FgGraceResult Update(bool rawTarget, unsigned long nowMs, unsigned long graceMs = kFgLeaveGraceMs) {
        if (rawTarget) {
            wasTarget_ = true;
            leaving_   = false;
            leftSince_ = 0;
            return { true, false };
        }
        if (!wasTarget_) {
            leaving_   = false;
            leftSince_ = 0;
            return { false, true };
        }
        if (!leaving_) {
            leaving_   = true;
            leftSince_ = nowMs;
        }
        if ((unsigned long)(nowMs - leftSince_) >= graceMs) {
            wasTarget_ = false;
            leaving_   = false;
            leftSince_ = 0;
            return { false, true };
        }
        return { true, false };
    }

    bool InGrace() const { return leaving_; }

private:
    bool          wasTarget_ = false;
    bool          leaving_   = false;
    unsigned long leftSince_ = 0;
};
