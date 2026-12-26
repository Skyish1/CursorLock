/* CursorLock - core/ui_state.h | 纯逻辑布局几何、Apple G2 曲率、命中测试、步进器与弹簧 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace ui_geom {
constexpr float kWinWidth = 440.0f, kWinDefHeight = 640.0f, kWinMinHeight = 468.0f;
constexpr float kOuterPad = 16.0f, kCardPadX = 14.0f, kCardRadius = 16.0f, kBtnRadius = 10.0f, kKeycapRadius = 6.5f;
constexpr float kSearchBarH = 34.0f, kRowHeight = 38.0f, kSetRowHeight = 34.0f, kStepRowH = 38.0f;
} // namespace ui_geom

enum class ActiveTab { Lock = 0, Settings = 1 };

enum class ControlId {
    None = 0, TabLock, TabSettings, MasterSwitch, SearchBox, SearchClear, ProcList, ProcRow,
    BtnRefresh, BtnAddFile, BtnClear, HotkeyBtn, StepHoldMinus, StepHoldPlus,
    ToggleHotkeyBtn, ToggleHotkeyClear, QuickLockHotkeyBtn, QuickLockHotkeyClear,
    ThemeDark, ThemeLight, ThemeSystem, LangZh, LangEn, BoundsVisible, BoundsWhole, BoundsClient,
    SwExactMatch, SwRemember, SwAutoStart, SwStartMin, SwCloseToTray, SwShowToast, SwPlaySound,
    StepPollLockMinus, StepPollLockPlus, StepPollIdleMinus, StepPollIdlePlus,
    BtnConfigOpen, BtnConfigChange, BtnConfigReset
};

struct UiRect {
    float l = 0, t = 0, r = 0, b = 0;
    float Width()  const { return r - l; }
    float Height() const { return b - t; }
    bool  Contains(float x, float y) const { return x >= l && x < r && y >= t && y < b; }
};

struct StepperRects { UiRect box, minus, value, plus; };

struct UiLayout {
    float winW = ui_geom::kWinWidth, winH = ui_geom::kWinDefHeight;
    UiRect segTrack, tabLock, tabSettings;
    UiRect heroCard, heroIcon, masterSwitch, heroHotkeyStrip, heroHintStrip;
    float  heroDividerY = 0, procHeaderY = 0;
    UiRect listCard, searchBox, searchClear, listViewport;
    float  listContentH = 0;
    UiRect btnRefresh, btnAddFile, btnClear;

    UiRect settingsViewport;
    float  settingsContentTop = 46.0f, settingsContentH = 0;
    float  secHotkeyY = 0, secBehaviorY = 0, secPollY = 0;
    UiRect cardHotkey, rowHotkey, hotkeyBtn, riskyWarnRect, rowHold, rowToggleHotkey, toggleHotkeyBtn, toggleHotkeyClear;
    UiRect rowQuickLockHotkey, quickLockHotkeyBtn, quickLockHotkeyClear;
    bool   showRiskyWarn = false;
    StepperRects stepHold;
    UiRect cardBehavior, rowTheme, themeTrack, themeBtns[3], rowLang, langTrack, langBtns[2], rowBounds, boundsTrack, boundsBtns[3];
    UiRect behaviorRows[7], switches[7];
    UiRect cardPoll, rowPollLock, rowPollIdle;
    StepperRects stepPollLock, stepPollIdle;
    float  secConfigY = 0;
    UiRect cardConfig, rowConfigPath, rowConfigBtns, btnConfigOpen, btnConfigChange, btnConfigReset;
};

struct RowFilterItem { std::wstring name, title; bool checked = false, running = false; };

/* Apple 三段式严格 G2 连续曲率单角几何（κ(0)≡0 接直边，κ(1)≡1/r 接中央圆弧） */
struct AppleG2Corner {
    bool  isExactArc = true;
    float r = 0, p = 0, x1 = 0, x2 = 0, p3x = 0, p3y = 0, betaDeg = 0;
};

AppleG2Corner       ComputeAppleG2Corner(float r, float smoothing, float halfMin);
UiLayout            ComputeLayout(float winW, float winH, bool hasHint, bool hasRiskyHotkey, size_t procCount);
float               ClampScroll(float scrollY, float contentH, float viewportH);
ControlId           HitTestLayout(const UiLayout& lay, ActiveTab tab, float x, float y, float listScrollY, float settingsScrollY,
                                  size_t procCount, int& outRowIndex, bool hasSearchText = false,
                                  bool hasToggleHotkey = false, bool hasQuickLockHotkey = false);
ControlId           HitTestStepperBox(const UiLayout& lay, ActiveTab tab, float x, float y, float settingsScrollY);
uint32_t            StepAdjust(uint32_t current, int dir, uint32_t step, uint32_t shiftStep, bool shiftHeld, uint32_t lo, uint32_t hi);
uint32_t            StepHoldMs(uint32_t current, int dir, bool shiftHeld, uint32_t lo, uint32_t hi);
ControlId           NextFocusControl(ActiveTab tab, ControlId current, bool backwards, bool clearEnabled, bool hasProcs);
bool                IsStepperControl(ControlId id);
UiRect              ControlFocusRect(const UiLayout& lay, ControlId id, float settingsScrollY, float& outRadius);
float               EnsureSettingsControlVisible(const UiLayout& lay, ControlId id, float curScrollY);
float               EnsureRowVisible(const UiLayout& lay, int rowIdx, float curScrollY);
std::vector<size_t> FilterAndOrderRows(const std::vector<RowFilterItem>& rows, const std::wstring& query);
bool                ShouldRefreshPidCache(bool pidInMap, bool hwndSeen, bool hwndPidChanged, uint32_t elapsedSinceRefreshMs);

struct SpringValue { float pos = 0, vel = 0; void Snap(float v) { pos = v; vel = 0; } };
bool StepSpring(SpringValue& sv, float target, float dtSec, float omega = 22.0f, float zeta = 0.96f, float eps = 0.001f);
