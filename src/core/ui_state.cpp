/* CursorLock - core/ui_state.cpp */
#include "ui_state.h"
#include "text.h"
#include <math.h>

namespace {
using namespace ui_geom;
constexpr float kPi = 3.14159265358979323846f;

StepperRects MakeStepper(float rightX, float rowTop, float rowH) {
    const float w = 144.0f, h = 26.0f, bw = 32.0f, t = rowTop + (rowH - h) * 0.5f, l = rightX - w;
    return { { l, t, rightX, t + h }, { l, t, l + bw, t + h }, { l + bw, t, rightX - bw, t + h }, { rightX - bw, t, rightX, t + h } };
}

UiRect MakeSwitch(float rightX, float rowTop, float rowH, float swW, float swH) {
    const float t = rowTop + (rowH - swH) * 0.5f;
    return { rightX - swW, t, rightX, t + swH };
}

void MakeSeg(float innerR, float rowTop, float rowH, float trackW, int count, UiRect& trk, UiRect* btns) {
    const float h = 25.0f, t = rowTop + (rowH - h) * 0.5f, bw = (trackW - 4.0f) / (float)count;
    trk = { innerR - trackW, t, innerR, t + h };
    for (int i = 0; i < count; ++i)
        btns[i] = { trk.l + 2.0f + bw * (float)i, t + 2.0f, trk.l + 2.0f + bw * (float)(i + 1), t + h - 2.0f };
}
} // namespace

AppleG2Corner ComputeAppleG2Corner(float r, float smoothing, float halfMin) {
    AppleG2Corner c;
    if (r <= 0.25f || halfMin <= 0.25f) return c;
    if (r > halfMin) r = halfMin;
    c.r = r;
    smoothing = smoothing < 0.0f ? 0.0f : (smoothing > 0.75f ? 0.75f : smoothing);
    float p = r * (1.0f + smoothing);
    if (p > halfMin) p = halfMin;
    const float sEff = (p / r) - 1.0f;
    if (sEff <= 0.01f) { c.p = r; return c; }

    const float beta = (kPi * 0.25f) * sEff, hb = beta * 0.5f;
    const float sinHB = sinf(hb), cosHB = cosf(hb);
    const float x2 = -r * (1.0f - sinHB / cosHB);
    const float x1 = x2 - (3.0f * r * sinHB) / (4.0f * cosHB * cosHB * cosHB);
    if (!(-p + 0.001f < x1 && x1 < x2)) { c.p = r; return c; }

    c.isExactArc = false; c.p = p; c.x1 = x1; c.x2 = x2;
    c.p3x = -r + r * sinf(beta); c.p3y = r - r * cosf(beta); c.betaDeg = beta * (180.0f / kPi);
    return c;
}

UiLayout ComputeLayout(float winW, float winH, bool hasHint, bool hasRiskyHotkey, size_t procCount) {
    UiLayout lay;
    lay.winW = winW > 320.0f ? winW : 320.0f;
    lay.winH = winH > 360.0f ? winH : 360.0f;
    const float cardL = kOuterPad, cardR = lay.winW - kOuterPad, cardW = cardR - cardL, innerR = cardR - kCardPadX;

    const float segW = cardW < 196.0f ? cardW : 196.0f, segL = (lay.winW - segW) * 0.5f;
    lay.segTrack    = { segL, 8.0f, segL + segW, 38.0f };
    lay.tabLock     = { segL + 3.0f, 11.0f, segL + segW * 0.5f - 1.0f, 35.0f };
    lay.tabSettings = { segL + segW * 0.5f + 1.0f, 11.0f, segL + segW - 3.0f, 35.0f };

    /* 锁定视图 */
    const float heroTop = 48.0f, upperH = 56.0f, lowerH = hasHint ? 56.0f : 36.0f;
    lay.heroDividerY    = heroTop + upperH;
    lay.heroCard        = { cardL, heroTop, cardR, lay.heroDividerY + lowerH };
    lay.heroIcon        = { cardL + kCardPadX, heroTop + 10.0f, cardL + kCardPadX + 36.0f, heroTop + 46.0f };
    lay.masterSwitch    = MakeSwitch(innerR, heroTop, upperH, 44.0f, 26.0f);
    lay.heroHotkeyStrip = { cardL + kCardPadX, lay.heroDividerY + 6.0f, innerR, lay.heroDividerY + 30.0f };
    lay.heroHintStrip   = hasHint ? UiRect{ cardL + kCardPadX, lay.heroDividerY + 31.0f, innerR, lay.heroCard.b - 6.0f } : UiRect{};

    const float btnH = 34.0f, gap = 8.0f, actionY = lay.winH - kOuterPad - btnH;
    float sideW = 84.0f, midW = 144.0f;
    if (sideW * 2.0f + midW + gap * 2.0f > cardW) { sideW = (cardW - gap * 2.0f) * 0.27f; midW = (cardW - gap * 2.0f) - sideW * 2.0f; }
    lay.btnRefresh = { cardL, actionY, cardL + sideW, actionY + btnH };
    lay.btnAddFile = { lay.btnRefresh.r + gap, actionY, lay.btnRefresh.r + gap + midW, actionY + btnH };
    lay.btnClear   = { cardR - sideW, actionY, cardR, actionY + btnH };

    lay.procHeaderY  = lay.heroCard.b + 14.0f;
    const float lTop = lay.procHeaderY + 21.0f, lBot = actionY - 12.0f;
    lay.listCard     = { cardL, lTop, cardR, lBot > lTop + 96.0f ? lBot : lTop + 96.0f };
    lay.searchBox    = { lay.listCard.l + 1.0f, lay.listCard.t + 1.0f, lay.listCard.r - 1.0f, lay.listCard.t + 1.0f + kSearchBarH };
    lay.searchClear  = { lay.searchBox.r - 28.0f, lay.searchBox.t + 4.0f, lay.searchBox.r - 4.0f, lay.searchBox.b - 4.0f };
    lay.listViewport = { lay.listCard.l + 1.0f, lay.searchBox.b + 1.0f, lay.listCard.r - 1.0f, lay.listCard.b - 1.0f };
    lay.listContentH = (float)procCount * kRowHeight;

    /* 设置视图 */
    lay.settingsViewport = { 0.0f, 44.0f, lay.winW, lay.winH - 8.0f };
    lay.settingsContentTop = 46.0f;
    float cy = lay.settingsContentTop;
    auto Row = [&](float h) { UiRect r = { cardL, cy, cardR, cy + h }; cy += h; return r; };

    lay.secHotkeyY = cy; cy += 19.0f;
    const float g1Top = cy, hkBtnW = cardW < 340.0f ? 136.0f : 168.0f;
    lay.rowHotkey = Row(40.0f);
    lay.hotkeyBtn = { innerR - hkBtnW, lay.rowHotkey.t + 6.0f, innerR, lay.rowHotkey.t + 34.0f };
    lay.showRiskyWarn = hasRiskyHotkey;
    if (hasRiskyHotkey) { lay.riskyWarnRect = { cardL + kCardPadX, cy - 2.0f, innerR, cy + 18.0f }; cy += 21.0f; }
    lay.rowHold  = Row(kStepRowH); lay.stepHold = MakeStepper(innerR, lay.rowHold.t, kStepRowH);
    lay.rowToggleHotkey      = Row(40.0f);
    lay.toggleHotkeyBtn      = { innerR - hkBtnW, lay.rowToggleHotkey.t + 6.0f, innerR, lay.rowToggleHotkey.t + 34.0f };
    lay.toggleHotkeyClear    = { lay.toggleHotkeyBtn.r - 26.0f, lay.toggleHotkeyBtn.t + 2.0f, lay.toggleHotkeyBtn.r - 2.0f, lay.toggleHotkeyBtn.b - 2.0f };
    lay.rowQuickLockHotkey   = Row(40.0f);
    lay.quickLockHotkeyBtn   = { innerR - hkBtnW, lay.rowQuickLockHotkey.t + 6.0f, innerR, lay.rowQuickLockHotkey.t + 34.0f };
    lay.quickLockHotkeyClear = { lay.quickLockHotkeyBtn.r - 26.0f, lay.quickLockHotkeyBtn.t + 2.0f, lay.quickLockHotkeyBtn.r - 2.0f, lay.quickLockHotkeyBtn.b - 2.0f };
    lay.cardHotkey = { cardL, g1Top, cardR, cy };

    cy += 11.0f; lay.secBehaviorY = cy; cy += 19.0f;
    const float g2Top = cy, seg3W = cardW < 340.0f ? 144.0f : 174.0f;
    lay.rowTheme  = Row(kSetRowHeight); MakeSeg(innerR, lay.rowTheme.t,  kSetRowHeight, seg3W, 3, lay.themeTrack,  lay.themeBtns);
    lay.rowLang   = Row(kSetRowHeight); MakeSeg(innerR, lay.rowLang.t,   kSetRowHeight, seg3W, 2, lay.langTrack,   lay.langBtns);
    lay.rowBounds = Row(kSetRowHeight); MakeSeg(innerR, lay.rowBounds.t, kSetRowHeight, seg3W, 3, lay.boundsTrack, lay.boundsBtns);
    for (int i = 0; i < 7; ++i) { lay.behaviorRows[i] = Row(kSetRowHeight); lay.switches[i] = MakeSwitch(innerR, lay.behaviorRows[i].t, kSetRowHeight, 36.0f, 20.0f); }
    lay.cardBehavior = { cardL, g2Top, cardR, cy };

    cy += 11.0f; lay.secPollY = cy; cy += 19.0f;
    const float g3Top = cy;
    lay.rowPollLock = Row(kStepRowH); lay.stepPollLock = MakeStepper(innerR, lay.rowPollLock.t, kStepRowH);
    lay.rowPollIdle = Row(kStepRowH); lay.stepPollIdle = MakeStepper(innerR, lay.rowPollIdle.t, kStepRowH);
    lay.cardPoll = { cardL, g3Top, cardR, cy };

    cy += 11.0f; lay.secConfigY = cy; cy += 19.0f;
    const float g4Top = cy;
    lay.rowConfigPath = Row(36.0f);
    lay.rowConfigBtns = Row(42.0f);
    const float cfgL = cardL + kCardPadX, cfgW = innerR - cfgL, cfgGap = 8.0f;
    const float cfgBtnW = (cfgW - cfgGap * 2.0f) / 3.0f;
    const float cfgBtnT = lay.rowConfigBtns.t + 7.0f, cfgBtnB = lay.rowConfigBtns.b - 7.0f;
    lay.btnConfigOpen   = { cfgL,                       cfgBtnT, cfgL + cfgBtnW,                      cfgBtnB };
    lay.btnConfigChange = { lay.btnConfigOpen.r + cfgGap, cfgBtnT, lay.btnConfigOpen.r + cfgGap + cfgBtnW, cfgBtnB };
    lay.btnConfigReset  = { lay.btnConfigChange.r + cfgGap, cfgBtnT, innerR,                          cfgBtnB };
    lay.cardConfig = { cardL, g4Top, cardR, cy };
    lay.settingsContentH = (cy + 10.0f) - lay.settingsContentTop;
    return lay;
}

float ClampScroll(float scrollY, float contentH, float viewportH) {
    const float mx = contentH - viewportH;
    return (mx <= 0.0f || scrollY < 0.0f) ? 0.0f : (scrollY > mx ? mx : scrollY);
}

ControlId HitTestLayout(const UiLayout& lay, ActiveTab tab, float x, float y, float listScrollY, float settingsScrollY,
                        size_t procCount, int& outRowIndex, bool hasSearchText, bool hasToggleHotkey, bool hasQuickLockHotkey) {
    outRowIndex = -1;
    if (lay.tabLock.Contains(x, y))     return ControlId::TabLock;
    if (lay.tabSettings.Contains(x, y)) return ControlId::TabSettings;

    if (tab == ActiveTab::Lock) {
        const struct { ControlId id; const UiRect* r; bool on; } items[] = {
            { ControlId::MasterSwitch, &lay.masterSwitch, true }, { ControlId::BtnRefresh, &lay.btnRefresh, true },
            { ControlId::BtnAddFile,   &lay.btnAddFile,   true }, { ControlId::BtnClear,   &lay.btnClear,   true },
            { ControlId::SearchClear,  &lay.searchClear,  hasSearchText }, { ControlId::SearchBox, &lay.searchBox, true }
        };
        for (const auto& it : items) if (it.on && it.r->Contains(x, y)) return it.id;
        if (procCount > 0 && lay.listViewport.Contains(x, y)) {
            const float relY = (y - lay.listViewport.t) + listScrollY;
            const int idx = relY >= 0.0f ? (int)(relY / kRowHeight) : -1;
            if (idx >= 0 && (size_t)idx < procCount) { outRowIndex = idx; return ControlId::ProcRow; }
        }
        return ControlId::None;
    }

    if (!lay.settingsViewport.Contains(x, y)) return ControlId::None;
    const float sy = y + settingsScrollY;
    if (hasToggleHotkey    && lay.toggleHotkeyClear.Contains(x, sy))    return ControlId::ToggleHotkeyClear;
    if (hasQuickLockHotkey && lay.quickLockHotkeyClear.Contains(x, sy)) return ControlId::QuickLockHotkeyClear;
    const struct { ControlId id; const UiRect* r; } sItems[] = {
        { ControlId::HotkeyBtn, &lay.hotkeyBtn }, { ControlId::StepHoldMinus, &lay.stepHold.minus }, { ControlId::StepHoldPlus, &lay.stepHold.plus },
        { ControlId::ToggleHotkeyBtn, &lay.toggleHotkeyBtn }, { ControlId::QuickLockHotkeyBtn, &lay.quickLockHotkeyBtn },
        { ControlId::ThemeDark, &lay.themeBtns[0] }, { ControlId::ThemeLight, &lay.themeBtns[1] }, { ControlId::ThemeSystem, &lay.themeBtns[2] },
        { ControlId::LangZh, &lay.langBtns[0] }, { ControlId::LangEn, &lay.langBtns[1] },
        { ControlId::BoundsVisible, &lay.boundsBtns[0] }, { ControlId::BoundsWhole, &lay.boundsBtns[1] }, { ControlId::BoundsClient, &lay.boundsBtns[2] },
        { ControlId::SwExactMatch, &lay.behaviorRows[0] }, { ControlId::SwRemember, &lay.behaviorRows[1] }, { ControlId::SwAutoStart, &lay.behaviorRows[2] },
        { ControlId::SwStartMin, &lay.behaviorRows[3] }, { ControlId::SwCloseToTray, &lay.behaviorRows[4] },
        { ControlId::SwShowToast, &lay.behaviorRows[5] }, { ControlId::SwPlaySound, &lay.behaviorRows[6] },
        { ControlId::StepPollLockMinus, &lay.stepPollLock.minus }, { ControlId::StepPollLockPlus, &lay.stepPollLock.plus },
        { ControlId::StepPollIdleMinus, &lay.stepPollIdle.minus }, { ControlId::StepPollIdlePlus, &lay.stepPollIdle.plus },
        { ControlId::BtnConfigOpen, &lay.btnConfigOpen }, { ControlId::BtnConfigChange, &lay.btnConfigChange },
        { ControlId::BtnConfigReset, &lay.btnConfigReset }
    };
    for (const auto& it : sItems) if (it.r->Contains(x, sy)) return it.id;
    return ControlId::None;
}

ControlId HitTestStepperBox(const UiLayout& lay, ActiveTab tab, float x, float y, float settingsScrollY) {
    if (tab != ActiveTab::Settings || !lay.settingsViewport.Contains(x, y)) return ControlId::None;
    const float sy = y + settingsScrollY;
    if (lay.stepHold.box.Contains(x, sy))     return ControlId::StepHoldPlus;
    if (lay.stepPollLock.box.Contains(x, sy)) return ControlId::StepPollLockPlus;
    if (lay.stepPollIdle.box.Contains(x, sy)) return ControlId::StepPollIdlePlus;
    return ControlId::None;
}

uint32_t StepAdjust(uint32_t current, int dir, uint32_t step, uint32_t shiftStep, bool shiftHeld, uint32_t lo, uint32_t hi) {
    if (lo > hi) return current;
    const uint32_t d = shiftHeld ? shiftStep : step;
    if (dir > 0) return (current >= hi || hi - current <= d) ? hi : (current + d < lo ? lo : current + d);
    if (dir < 0) return (current <= lo || current - lo <= d) ? lo : (current - d > hi ? hi : current - d);
    return current < lo ? lo : (current > hi ? hi : current);
}

uint32_t StepHoldMs(uint32_t current, int dir, bool shiftHeld, uint32_t lo, uint32_t hi) {
    if (lo > hi || dir == 0) return StepAdjust(current, 0, 0, 0, false, lo, hi);
    const bool fine = (current < 100u) || (current == 100u && dir < 0);
    const uint32_t s = fine ? (shiftHeld ? 50u : 10u) : (shiftHeld ? 200u : 50u);
    if (dir > 0) {
        if (current >= hi) return hi;
        const uint32_t n = ((current / s) + 1u) * s;
        return (n <= current || n > hi) ? hi : (n < lo ? lo : n);
    }
    if (current <= lo) return lo;
    const uint32_t rem = current % s, n = rem ? (current - rem) : (current > s ? current - s : lo);
    return n < lo ? lo : (n > hi ? hi : n);
}

ControlId NextFocusControl(ActiveTab tab, ControlId current, bool backwards, bool clearEnabled, bool hasProcs) {
    static const ControlId kLockOrder[] = {
        ControlId::TabLock, ControlId::TabSettings, ControlId::MasterSwitch, ControlId::SearchBox, ControlId::ProcList,
        ControlId::BtnRefresh, ControlId::BtnAddFile, ControlId::BtnClear
    };
    static const ControlId kSetOrder[] = {
        ControlId::TabLock, ControlId::TabSettings,
        ControlId::HotkeyBtn, ControlId::StepHoldMinus, ControlId::StepHoldPlus, ControlId::ToggleHotkeyBtn, ControlId::QuickLockHotkeyBtn,
        ControlId::ThemeDark, ControlId::ThemeLight, ControlId::ThemeSystem, ControlId::LangZh, ControlId::LangEn,
        ControlId::BoundsVisible, ControlId::BoundsWhole, ControlId::BoundsClient,
        ControlId::SwExactMatch, ControlId::SwRemember, ControlId::SwAutoStart, ControlId::SwStartMin, ControlId::SwCloseToTray,
        ControlId::SwShowToast, ControlId::SwPlaySound,
        ControlId::StepPollLockMinus, ControlId::StepPollLockPlus, ControlId::StepPollIdleMinus, ControlId::StepPollIdlePlus
    };
    const ControlId* order = tab == ActiveTab::Lock ? kLockOrder : kSetOrder;
    const int count = (int)(tab == ActiveTab::Lock ? (sizeof(kLockOrder) / sizeof(kLockOrder[0])) : (sizeof(kSetOrder) / sizeof(kSetOrder[0])));
    int curIdx = -1;
    for (int i = 0; i < count; ++i) if (order[i] == current) { curIdx = i; break; }
    const int step = backwards ? -1 : 1;
    int idx = curIdx < 0 ? (backwards ? count - 1 : 0) : (curIdx + step + count) % count;
    for (int tries = 0; tries < count; ++tries, idx = (idx + step + count) % count)
        if (!((order[idx] == ControlId::BtnClear && !clearEnabled) || (order[idx] == ControlId::ProcList && !hasProcs))) return order[idx];
    return order[0];
}

bool IsStepperControl(ControlId id) {
    return id == ControlId::StepHoldMinus || id == ControlId::StepHoldPlus ||
           id == ControlId::StepPollLockMinus || id == ControlId::StepPollLockPlus ||
           id == ControlId::StepPollIdleMinus || id == ControlId::StepPollIdlePlus;
}

UiRect ControlFocusRect(const UiLayout& lay, ControlId id, float settingsScrollY, float& outRadius) {
    struct FocusItem { ControlId id; const UiRect* r; float rad; bool scroll; };
    const FocusItem items[] = {
        { ControlId::TabLock,           &lay.tabLock,            8.0f,              false },
        { ControlId::TabSettings,       &lay.tabSettings,        8.0f,              false },
        { ControlId::MasterSwitch,      &lay.masterSwitch,       lay.masterSwitch.Height() * 0.5f, false },
        { ControlId::SearchBox,         &lay.searchBox,          kCardRadius - 1.0f, false },
        { ControlId::ProcList,          &lay.listCard,           kCardRadius,       false },
        { ControlId::BtnRefresh,        &lay.btnRefresh,         kBtnRadius,        false },
        { ControlId::BtnAddFile,        &lay.btnAddFile,         kBtnRadius,        false },
        { ControlId::BtnClear,          &lay.btnClear,           kBtnRadius,        false },
        { ControlId::HotkeyBtn,          &lay.hotkeyBtn,          kBtnRadius,        true },
        { ControlId::ToggleHotkeyBtn,    &lay.toggleHotkeyBtn,    kBtnRadius,        true },
        { ControlId::QuickLockHotkeyBtn, &lay.quickLockHotkeyBtn, kBtnRadius,        true },
        { ControlId::StepHoldMinus,      &lay.stepHold.minus,     kBtnRadius,        true },
        { ControlId::StepHoldPlus,       &lay.stepHold.plus,      kBtnRadius,        true },
        { ControlId::ThemeDark,          &lay.themeBtns[0],       6.0f,              true },
        { ControlId::ThemeLight,         &lay.themeBtns[1],       6.0f,              true },
        { ControlId::ThemeSystem,        &lay.themeBtns[2],       6.0f,              true },
        { ControlId::LangZh,             &lay.langBtns[0],        6.0f,              true },
        { ControlId::LangEn,             &lay.langBtns[1],        6.0f,              true },
        { ControlId::BoundsVisible,      &lay.boundsBtns[0],      6.0f,              true },
        { ControlId::BoundsWhole,        &lay.boundsBtns[1],      6.0f,              true },
        { ControlId::BoundsClient,       &lay.boundsBtns[2],      6.0f,              true },
        { ControlId::SwExactMatch,       &lay.switches[0],        10.0f,             true },
        { ControlId::SwRemember,         &lay.switches[1],        10.0f,             true },
        { ControlId::SwAutoStart,        &lay.switches[2],        10.0f,             true },
        { ControlId::SwStartMin,         &lay.switches[3],        10.0f,             true },
        { ControlId::SwCloseToTray,      &lay.switches[4],        10.0f,             true },
        { ControlId::SwShowToast,        &lay.switches[5],        10.0f,             true },
        { ControlId::SwPlaySound,        &lay.switches[6],        10.0f,             true },
        { ControlId::StepPollLockMinus, &lay.stepPollLock.minus, kBtnRadius,        true },
        { ControlId::StepPollLockPlus,  &lay.stepPollLock.plus,  kBtnRadius,        true },
        { ControlId::StepPollIdleMinus, &lay.stepPollIdle.minus, kBtnRadius,        true },
        { ControlId::StepPollIdlePlus,  &lay.stepPollIdle.plus,  kBtnRadius,        true },
        { ControlId::BtnConfigOpen,     &lay.btnConfigOpen,      8.0f,              true },
        { ControlId::BtnConfigChange,   &lay.btnConfigChange,    8.0f,              true },
        { ControlId::BtnConfigReset,    &lay.btnConfigReset,     8.0f,              true }
    };
    outRadius = kBtnRadius;
    for (const auto& it : items) {
        if (it.id != id) continue;
        outRadius = it.rad;
        const UiRect& r = *it.r;
        return it.scroll ? UiRect{ r.l, r.t - settingsScrollY, r.r, r.b - settingsScrollY } : r;
    }
    return {};
}

float EnsureSettingsControlVisible(const UiLayout& lay, ControlId id, float curScrollY) {
    if (id == ControlId::None || id == ControlId::TabLock || id == ControlId::TabSettings) return curScrollY;
    float dummy = 0.0f;
    const UiRect r = ControlFocusRect(lay, id, 0.0f, dummy);
    if (r.Height() <= 0.0f) return curScrollY;
    float next = curScrollY;
    if (r.t - 10.0f < lay.settingsViewport.t + curScrollY)      next = (r.t - 10.0f) - lay.settingsViewport.t;
    else if (r.b + 10.0f > lay.settingsViewport.b + curScrollY) next = (r.b + 10.0f) - lay.settingsViewport.b;
    return ClampScroll(next, lay.settingsContentH, lay.settingsViewport.Height());
}

float EnsureRowVisible(const UiLayout& lay, int rowIdx, float curScrollY) {
    if (rowIdx < 0) return curScrollY;
    const float rowT = (float)rowIdx * kRowHeight, rowB = rowT + kRowHeight, vpH = lay.listViewport.Height();
    const float next = rowT < curScrollY ? rowT : (rowB > curScrollY + vpH ? rowB - vpH : curScrollY);
    return ClampScroll(next, lay.listContentH, vpH);
}

std::vector<size_t> FilterAndOrderRows(const std::vector<RowFilterItem>& rows, const std::wstring& query) {
    const std::wstring q = ToLower(Trim(query));
    std::vector<size_t> t[3];
    for (size_t i = 0; i < rows.size(); ++i) {
        if (!q.empty() && ToLower(rows[i].name).find(q) == std::wstring::npos && ToLower(rows[i].title).find(q) == std::wstring::npos) continue;
        t[rows[i].checked ? (rows[i].running ? 0 : 1) : 2].push_back(i);
    }
    std::vector<size_t> out;
    out.reserve(t[0].size() + t[1].size() + t[2].size());
    for (int k = 0; k < 3; ++k) out.insert(out.end(), t[k].begin(), t[k].end());
    return out;
}

bool ShouldRefreshPidCache(bool pidInMap, bool hwndSeen, bool hwndPidChanged, uint32_t elapsedSinceRefreshMs) {
    return !pidInMap || hwndPidChanged || (!hwndSeen && elapsedSinceRefreshMs >= 2000u) || elapsedSinceRefreshMs >= 30000u;
}

bool StepSpring(SpringValue& sv, float target, float dtSec, float omega, float zeta, float eps) {
    if (dtSec <= 0.0f || omega <= 0.0f) { sv.Snap(target); return false; }
    if (dtSec > 0.05f) dtSec = 0.05f;
    const int steps = dtSec > 0.004f ? (int)ceilf(dtSec / 0.004f) : 1;
    const float h = dtSec / (float)steps, k = omega * omega, c = 2.0f * zeta * omega;
    for (int i = 0; i < steps; ++i) {
        sv.vel += (k * (target - sv.pos) - c * sv.vel) * h;
        sv.pos += sv.vel * h;
    }
    if (fabsf(target - sv.pos) <= eps && fabsf(sv.vel) <= eps * 8.0f) { sv.Snap(target); return false; }
    return true;
}
