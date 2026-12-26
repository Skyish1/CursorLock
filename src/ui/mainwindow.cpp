/* CursorLock - ui/mainwindow.cpp | 0Hz 事件驱动 + 自适应刷新率弹簧 + 预热零卡顿 + 托盘深度休眠 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN

#include "../core/guidance.h"
#include "../core/hotkey.h"
#include "../core/i18n.h"
#include "../core/keyword.h"
#include "../core/lockpolicy.h"
#include "../core/settings.h"
#include "../core/text.h"
#include "../core/ui_state.h"
#include "config_io.h"
#include "proclist.h"
#include "renderer.h"
#include "theme.h"
#include "toast.h"
#include "tray.h"
#include "../../resource.h"

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace {
constexpr const wchar_t *APP_CLASS = L"CursorLockWndClass", *MUTEX_NAME = L"CursorLock_SingleInstance_Mutex";
constexpr UINT_PTR IDT_POLL = 2001, IDT_STEPPER = 2002, IDT_ANIM = 2003, IDT_WARM = 2004, IDT_AUDIO_UNLOAD = 2005;
constexpr int ID_HOTKEY_TOGGLE = 1, ID_HOTKEY_QUICKLOCK = 2;
constexpr UINT POLL_CAPTURE_MS = 15;

enum SpIdx { SP_TAB, SP_THEME, SP_LANG, SP_BOUNDS, SP_SW0, SP_SW1, SP_SW2, SP_SW3, SP_SW4, SP_SW5, SP_SW6, SP_SW7, SP_LSC, SP_SSC, SP_CNT };
struct SpSpec { float omega, zeta, eps, vEps; };
constexpr SpSpec kSp[SP_CNT] = {
    { 19.5f, 0.96f, 0.001f, 0.008f }, { 23.0f, 0.92f, 0.001f, 0.008f }, { 23.0f, 0.92f, 0.001f, 0.008f }, { 23.0f, 0.92f, 0.001f, 0.008f },
    { 25.0f, 0.88f, 0.001f, 0.008f }, { 25.0f, 0.88f, 0.001f, 0.008f }, { 25.0f, 0.88f, 0.001f, 0.008f },
    { 25.0f, 0.88f, 0.001f, 0.008f }, { 25.0f, 0.88f, 0.001f, 0.008f }, { 25.0f, 0.88f, 0.001f, 0.008f },
    { 25.0f, 0.88f, 0.001f, 0.008f }, { 25.0f, 0.88f, 0.001f, 0.008f },
    { 24.0f, 1.00f, 0.350f, 2.000f }, { 24.0f, 1.00f, 0.350f, 2.000f }
};

struct AppState;
AppState* g_winEventApp = nullptr;

template<typename Fn>
Fn GetProc(const wchar_t* mod, const char* name) {
    Fn fn = nullptr;
    if (HMODULE m = GetModuleHandleW(mod)) if (FARPROC r = GetProcAddress(m, name)) memcpy(&fn, &r, sizeof(fn));
    return fn;
}

void TrimDormantMemory() { HeapCompact(GetProcessHeap(), 0); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }

void AdjustWindowRectDpi(RECT* rc, DWORD st, BOOL menu, DWORD ex, UINT dpi) {
    static auto fn = GetProc<BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT)>(L"user32.dll", "AdjustWindowRectExForDpi");
    if (fn) fn(rc, st, menu, ex, dpi); else AdjustWindowRectEx(rc, st, menu, ex);
}

UINT QueryMonitorHz(HWND hwnd) {
    HMONITOR hm = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : nullptr;
    MONITORINFOEXW mi = {}; mi.cbSize = sizeof(mi); DEVMODEW dm = {}; dm.dmSize = sizeof(dm);
    if (hm && GetMonitorInfoW(hm, &mi) && EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) &&
        dm.dmDisplayFrequency >= 50 && dm.dmDisplayFrequency <= 360) return dm.dmDisplayFrequency;
    return 60;
}

struct AppState {
    HINSTANCE hInst = nullptr; HWND hwnd = nullptr; HICON hIconBig = nullptr, hIconSml = nullptr;
    HWINEVENTHOOK fgHook = nullptr, desktopHook = nullptr;
    UiRenderer renderer; TrayController tray; StatusFeedback feedback; UINT msgTaskbarCreated = 0;

    Settings cfg; bool darkMode = true; std::wstring iniPath, exePath, exeDir;
    ConfigLocation cfgLoc;
    std::vector<ProcEntry> rows; std::vector<bool> rowChecked; std::vector<size_t> visibleOrder; std::vector<std::wstring> runningNames;
    PidNameCache pidCache; int runningCount = 0; bool uiHydrated = false; std::wstring searchQuery; bool searchFocused = false;
    uint32_t lastRunningSyncSeq = 0;
    bool startupHkRegFailed = false;

    HotkeyCapture capture; int captureTarget = 0; std::wstring capturePreview;
    UnlockSwitch unlock; FgGraceTracker fgGrace; GuidanceOutput guidance; UiState lastTrayState = UiState::Idle;
    bool locked = false, fgMatch = false; UINT timerMs = 0;
    HWND lastFgWnd = nullptr, lastLockedHwnd = nullptr, lastMatchedHwnd = nullptr; DWORD lastFgPid = 0, lastClipTick = 0;
    bool lastLockedMonMode = false; ClipRect lastLockedRect = {};
    std::wstring lastFgName, lastMatchedFgName, rebuildCheckFor, autoRebuiltFor;

    HWND clipCacheHwnd = nullptr; LockBoundsMode clipCacheMode = LockBoundsMode::VisibleFrame;
    ClipRect clipCacheWinRc = {}, clipCacheOutRc = {}; bool clipCacheValid = false; DWORD clipCacheTick = 0;

    bool evalCacheValid = false, lastUiQuickLock = false;
    bool lastEvalEnabled = false, lastEvalHkHeld = false, lastEvalLatched = false;
    bool lastEvalExact = false, lastEvalEn = false, lastEvalQuickLock = false, lastEvalLockable = false;
    UINT lastEvalHkMods = 0, lastEvalHkVk = 0;
    std::wstring lastEvalFg, lastEvalQuickLabel;

    bool quickLockActive = false, quickLockMonitorMode = false;
    HWND quickLockHwnd = nullptr; HMONITOR quickLockMon = nullptr; std::wstring quickLockLabel;

    bool feedbackReady = false, lastFeedbackQuickLock = false; UiState lastFeedbackState = UiState::Idle;
    HMONITOR lastFeedbackQuickMon = nullptr;

    int dpi = 96; float winW = ui_geom::kWinWidth, winH = ui_geom::kWinDefHeight;
    ActiveTab tab = ActiveTab::Lock; UiLayout layout;
    ControlId hoverCtrl = ControlId::None, pressCtrl = ControlId::None, focusCtrl = ControlId::None, repeatCtrl = ControlId::None;
    bool hoverQuickLock = false, pressQuickLock = false;
    bool showFocusRing = false, swallowNextUp = false, trackingMouse = false, repeatStarted = false, repeatDirty = false;
    int hoverRow = -1, pressRow = -1, selectedRow = -1;
    float listScrollY = 0, settingsScrollY = 0, listScrollTgt = 0, setScrollTgt = 0;

    RenderAnimState anim; SpringValue sp[SP_CNT]; LARGE_INTEGER qpcFreq = {}, animLastQpc = {};
    UINT monitorHz = 60, animTimerMs = 16; HMONITOR lastMon = nullptr;
    bool animRunning = false, hiResPeriod = false; HMODULE hWinmm = nullptr;

    int   S(int px) const { return MulDiv(px, dpi, 96); }
    int   SF(float d) const { return MulDiv((int)(d + 0.5f), dpi, 96); }
    float PxToDip(int p) const { return (float)p * 96.0f / (float)dpi; }
    bool  IsShown() const { return hwnd && IsWindowVisible(hwnd); }
    void  Repaint() const { if (IsShown()) InvalidateRect(hwnd, nullptr, FALSE); }
    bool  IsEn() const { return cfg.lang == LangMode::EnUS; }
    const i18n::Strings& Tr() const { return i18n::Get(IsEn()); }
    void  ShowNotice(const std::wstring& msg, bool isError = false) {
        if (hwnd && !msg.empty()) feedback.ShowNotice(msg, isError, darkMode, hwnd, dpi, IsEn());
    }
    bool  SaveConfig(bool notifyOnFail = true) {
        if (SaveSettingsToFile(iniPath, cfg)) return true;
        if (notifyOnFail) ShowNotice(Tr().toastSaveFailed, true);
        return false;
    }
    bool  HitTestQuickLockPill(float dipX, float dipY) const {
        if (tab != ActiveTab::Lock) return false;
        const UiRect r = UiRenderer::HeroQuickLockPillRect(layout, quickLockActive, IsEn());
        return r.Width() > 1.0f && r.Contains(dipX, dipY);
    }
    bool* SwPtr(int i) {
        bool* p[8] = { &cfg.enabled, &cfg.exactMatch, &cfg.rememberSelection, &cfg.autoStart,
                       &cfg.startMinimized, &cfg.closeToTray, &cfg.showToast, &cfg.playSound };
        return p[i];
    }

    DWORD NowMonoMs() const {
        if (qpcFreq.QuadPart > 0) {
            LARGE_INTEGER c = {};
            QueryPerformanceCounter(&c);
            const unsigned long long q = (unsigned long long)c.QuadPart;
            const unsigned long long f = (unsigned long long)qpcFreq.QuadPart;
            return (DWORD)((q / f) * 1000ull + ((q % f) * 1000ull) / f);
        }
        return GetTickCount();
    }

    static ClipRect GetVirtualScreenClipRect() {
        const long x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        const long w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        return { x, y, x + w, y + h };
    }
    static ClipRect ToClipRect(const RECT& r) { return { r.left, r.top, r.right, r.bottom }; }

    ControlId HitTest(LPARAM lp, int& row) const {
        return HitTestLayout(layout, tab, PxToDip(GET_X_LPARAM(lp)), PxToDip(GET_Y_LPARAM(lp)),
                             listScrollY, settingsScrollY, visibleOrder.size(), row, !searchQuery.empty(),
                             cfg.toggleHotkeyVk != 0, cfg.quickLockHotkeyVk != 0);
    }

    void RefreshMonitorHz(bool force = true) {
        HMONITOR hm = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : nullptr;
        if (!force && hm == lastMon) return;
        lastMon = hm; monitorHz = QueryMonitorHz(hwnd);
        UINT ms = (UINT)(1000u / (monitorHz > 240u ? 240u : monitorHz));
        animTimerMs = ms < 4u ? 4u : (ms > 16u ? 16u : ms);
    }

    struct HotkeyRegStatus { bool toggleOk = true, quickLockOk = true; };

    HotkeyRegStatus SyncGlobalHotkeys() {
        HotkeyRegStatus st;
        if (!hwnd) return st;
        UnregisterHotKey(hwnd, ID_HOTKEY_TOGGLE);
        UnregisterHotKey(hwnd, ID_HOTKEY_QUICKLOCK);
        if (!capture.Active()) {
            if (cfg.toggleHotkeyVk && IsValidGlobalToggleVk(cfg.toggleHotkeyVk))
                st.toggleOk = RegisterHotKey(hwnd, ID_HOTKEY_TOGGLE, cfg.toggleHotkeyMods | MOD_NOREPEAT, cfg.toggleHotkeyVk) != FALSE;
            if (cfg.quickLockHotkeyVk && IsValidGlobalToggleVk(cfg.quickLockHotkeyVk))
                st.quickLockOk = RegisterHotKey(hwnd, ID_HOTKEY_QUICKLOCK, cfg.quickLockHotkeyMods | MOD_NOREPEAT, cfg.quickLockHotkeyVk) != FALSE;
        }
        return st;
    }

    void ClearQuickLock() {
        quickLockActive = false;
        quickLockMonitorMode = false;
        quickLockHwnd = nullptr;
        quickLockMon = nullptr;
        quickLockLabel.clear();
    }

    void SetHiResPeriod(bool on) {
        if (on == hiResPeriod) return;
        if (on && !hWinmm) hWinmm = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (hWinmm) if (FARPROC r = GetProcAddress(hWinmm, on ? "timeBeginPeriod" : "timeEndPeriod")) {
            typedef UINT (WINAPI *PFN)(UINT); PFN fn = nullptr; memcpy(&fn, &r, sizeof(fn));
            if (on) { if (fn(1) == 0) hiResPeriod = true; return; }
            fn(1);
        }
        hiResPeriod = false;
    }
    void UnloadWinmm() { SetHiResPeriod(false); if (hWinmm) { FreeLibrary(hWinmm); hWinmm = nullptr; } }

    void Targets(float t[SP_CNT]) const {
        t[SP_TAB] = tab == ActiveTab::Settings ? 1.0f : 0.0f;
        t[SP_THEME] = (float)(int)cfg.theme; t[SP_LANG] = (float)(int)cfg.lang; t[SP_BOUNDS] = (float)(int)cfg.boundsMode;
        const bool sw[8] = { cfg.enabled, cfg.exactMatch, cfg.rememberSelection, cfg.autoStart,
                             cfg.startMinimized, cfg.closeToTray, cfg.showToast, cfg.playSound };
        for (int i = 0; i < 8; ++i) t[SP_SW0 + i] = sw[i] ? 1.0f : 0.0f;
        t[SP_LSC] = listScrollTgt; t[SP_SSC] = setScrollTgt;
    }

    void CopySprings() {
        anim.tabPos = sp[SP_TAB].pos; anim.themePos = sp[SP_THEME].pos; anim.langPos = sp[SP_LANG].pos; anim.boundsPos = sp[SP_BOUNDS].pos;
        for (int i = 0; i < 8; ++i) anim.swPos[i] = sp[SP_SW0 + i].pos;
        listScrollY = sp[SP_LSC].pos; settingsScrollY = sp[SP_SSC].pos;
    }

    void SyncAnimInstant() { float t[SP_CNT]; Targets(t); for (int i = 0; i < SP_CNT; ++i) sp[i].Snap(t[i]); CopySprings(); }
    void StopAnimTimer()   { if (animRunning && hwnd) KillTimer(hwnd, IDT_ANIM); animRunning = false; SetHiResPeriod(false); }

    bool AnyAnimPending() const {
        float t[SP_CNT]; Targets(t);
        for (int i = 0; i < SP_CNT; ++i) if (fabsf(sp[i].pos - t[i]) > kSp[i].eps || fabsf(sp[i].vel) > kSp[i].vEps) return true;
        return false;
    }

    void StepAllSprings(float dt) {
        float t[SP_CNT]; Targets(t); bool act = false;
        for (int i = 0; i < SP_CNT; ++i) act |= StepSpring(sp[i], t[i], dt, kSp[i].omega, kSp[i].zeta, kSp[i].eps);
        CopySprings(); if (!act) StopAnimTimer();
    }

    void KickAnim(bool paintNow) {
        if (!IsShown() || !AnyAnimPending()) { if (!IsShown()) SyncAnimInstant(); StopAnimTimer(); return; }
        const bool starting = !animRunning;
        if (starting) { SetHiResPeriod(true); StepAllSprings(1.0f / (float)(monitorHz > 240u ? 240u : monitorHz)); }
        if (paintNow || starting) { InvalidateRect(hwnd, nullptr, FALSE); UpdateWindow(hwnd); }
        if (starting && AnyAnimPending()) { QueryPerformanceCounter(&animLastQpc); if (SetTimer(hwnd, IDT_ANIM, animTimerMs, nullptr)) animRunning = true; }
    }

    void TickAnimations() {
        if (!IsShown()) { SyncAnimInstant(); StopAnimTimer(); return; }
        LARGE_INTEGER now = {}; QueryPerformanceCounter(&now);
        float dt = qpcFreq.QuadPart > 0 ? (float)((double)(now.QuadPart - animLastQpc.QuadPart) / (double)qpcFreq.QuadPart) : (1.0f / (float)monitorHz);
        animLastQpc = now;
        if (dt < 0.001f) dt = 1.0f / (float)monitorHz; else if (dt > 0.033f) dt = 0.033f;
        StepAllSprings(dt);
        if (IsShown()) { InvalidateRect(hwnd, nullptr, FALSE); UpdateWindow(hwnd); }
    }

    void ApplyThemeChrome() { darkMode = theme::ResolveDarkMode(cfg.theme); if (hwnd) UiRenderer::ApplyWin11Chrome(hwnd, darkMode); }

    void RecomputeLayout() {
        layout = ComputeLayout(winW, winH, !guidance.hint.empty(), guidance.warnHotkey, visibleOrder.size());
        listScrollTgt   = ClampScroll(listScrollTgt,   layout.listContentH,     layout.listViewport.Height());
        setScrollTgt    = ClampScroll(setScrollTgt,    layout.settingsContentH, layout.settingsViewport.Height());
        listScrollY     = ClampScroll(listScrollY,     layout.listContentH,     layout.listViewport.Height());
        settingsScrollY = ClampScroll(settingsScrollY, layout.settingsContentH, layout.settingsViewport.Height());
        sp[SP_LSC].pos = listScrollY; sp[SP_SSC].pos = settingsScrollY;
        if (visibleOrder.empty()) selectedRow = -1; else if (selectedRow >= (int)visibleOrder.size()) selectedRow = (int)visibleOrder.size() - 1;
    }

    void RefreshHover() {
        POINT pt; RECT cr; if (!IsShown() || !GetCursorPos(&pt)) return;
        ScreenToClient(hwnd, &pt); GetClientRect(hwnd, &cr);
        if (!PtInRect(&cr, pt)) { hoverCtrl = ControlId::None; hoverRow = -1; hoverQuickLock = false; return; }
        const float dx = PxToDip(pt.x), dy = PxToDip(pt.y);
        hoverQuickLock = HitTestQuickLockPill(dx, dy);
        int row = -1;
        hoverCtrl = hoverQuickLock ? ControlId::None
                  : HitTestLayout(layout, tab, dx, dy, listScrollY, settingsScrollY, visibleOrder.size(), row,
                                  !searchQuery.empty(), cfg.toggleHotkeyVk != 0, cfg.quickLockHotkeyVk != 0);
        hoverRow = row;
    }

    void SyncRunningNamesFromPidCache() {
        runningNames.clear();
        runningNames.reserve(pidCache.pidToName.size());
        for (const auto& kv : pidCache.pidToName)
            if (!kv.second.empty()) runningNames.push_back(kv.second);
        std::sort(runningNames.begin(), runningNames.end(),
                  [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
        runningNames.erase(std::unique(runningNames.begin(), runningNames.end(),
                  [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }),
                  runningNames.end());
        lastRunningSyncSeq = pidCache.refreshSeq;
        evalCacheValid = false;
    }

    void UpdateVisibleOrder() {
        std::vector<RowFilterItem> items; items.reserve(rows.size());
        for (size_t i = 0; i < rows.size(); ++i) items.push_back({ rows[i].name, rows[i].title, i < rowChecked.size() && rowChecked[i], rows[i].running });
        visibleOrder = FilterAndOrderRows(items, searchQuery); RecomputeLayout(); RefreshHover();
    }

    int IndexOfProc(const std::wstring& n) const {
        for (size_t i = 0; i < rows.size(); ++i) if (_wcsicmp(rows[i].name.c_str(), n.c_str()) == 0) return (int)i;
        return -1;
    }

    void RebuildList() {
        const int px = S(20); ScanProcesses(px, px, rows, pidCache);
        SyncRunningNamesFromPidCache();
        runningCount = (int)rows.size();
        const ProcIconPixels phOff = MakePlaceholderIconPixels(px, px, false);
        const ProcIconPixels phOn  = MakePlaceholderIconPixels(px, px, true);
        const size_t scanEnd = rows.size();
        for (const auto& kw : cfg.keywords) {
            if (kw.empty() || IndexOfProc(kw) >= 0) continue;
            std::wstring matchedProc;
            if (!cfg.exactMatch) {
                const std::vector<std::wstring> single = { kw };
                for (size_t i = 0; i < scanEnd; ++i)
                    if (NameMatchesAny(rows[i].name, single, false)) { matchedProc = rows[i].name; break; }
                if (matchedProc.empty())
                    for (const auto& rn : runningNames)
                        if (NameMatchesAny(rn, single, false)) { matchedProc = rn; break; }
            }
            if (!matchedProc.empty()) {
                wchar_t sub[160] = {};
                swprintf_s(sub, _countof(sub), Tr().matchedProcFmt, matchedProc.c_str());
                rows.push_back({ kw, sub, phOn, true });
            } else {
                rows.push_back({ kw, Tr().notRunning, phOff, false });
            }
        }
        rowChecked.assign(rows.size(), false);
        for (size_t i = 0; i < rows.size(); ++i) rowChecked[i] = IndexOfName(cfg.keywords, rows[i].name) >= 0;
        uiHydrated = true; renderer.InvalidateTab(ActiveTab::Lock); UpdateVisibleOrder(); Repaint();
    }

    void UpdateTimerInterval() {
        if (!hwnd) return;
        const bool active = quickLockActive || (cfg.enabled && (locked || unlock.Unlocked() || fgMatch || fgGrace.InGrace()));
        UINT want = capture.Active() ? POLL_CAPTURE_MS
                  : active ? ComputeActivePollMs(cfg.pollLockedMs)
                  : (!fgHook ? cfg.pollIdleMs : 0u);
        if (timerMs == want) return;
        if (timerMs) { KillTimer(hwnd, IDT_POLL); timerMs = 0; }
        if (want && SetTimer(hwnd, IDT_POLL, want, nullptr)) timerMs = want;
    }

    static bool IsCursorInTargetWindow(HWND fg, POINT cp) {
        if (!fg) return false;
        HWND u = WindowFromPoint(cp);
        if (u == fg || (u && (IsChild(fg, u) || GetWindow(u, GW_OWNER) == fg))) return true;
        RECT wr = {};
        if (!GetWindowRect(fg, &wr) || !PtInRect(&wr, cp)) return false;
        return !u || ((GetWindowLongW(u, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0);
    }

    static bool IsOwnedByQuickLock(HWND fg, HWND qlHwnd) {
        if (!fg || !qlHwnd || fg == qlHwnd) return false;
        HWND rootQuick = GetAncestor(qlHwnd, GA_ROOTOWNER);
        if (!rootQuick) rootQuick = qlHwnd;
        if (HWND rootFg = GetAncestor(fg, GA_ROOTOWNER); rootFg && rootFg == rootQuick) return true;
        HWND cur = fg;
        for (int depth = 0; depth < 16 && cur; ++depth) {
            cur = GetWindow(cur, GW_OWNER);
            if (cur == qlHwnd) return true;
        }
        return false;
    }

    bool QueryWindowClipRect(HWND target, RECT& r) const {
        if (!target || !IsWindow(target) || !IsWindowVisible(target) || IsIconic(target) || IsWindowCloaked(target))
            return false;
        RECT cr = {};
        if (!GetClientRect(target, &cr) || cr.right <= cr.left || cr.bottom <= cr.top) return false;
        if (cfg.boundsMode == LockBoundsMode::VisibleFrame) return QueryVisibleWindowBounds(target, r);
        if (cfg.boundsMode == LockBoundsMode::WholeWindow)
            return GetWindowRect(target, &r) && r.right > r.left && r.bottom > r.top;
        POINT tl = { 0, 0 }, br = { cr.right, cr.bottom };
        if (ClientToScreen(target, &tl) && ClientToScreen(target, &br) && br.x > tl.x && br.y > tl.y) {
            r = { tl.x, tl.y, br.x, br.y };
            return true;
        }
        return false;
    }

    bool QueryCachedWindowClipRect(HWND target, RECT& r, DWORD now) {
        if (!target || !IsWindow(target) || !IsWindowVisible(target) || IsIconic(target)) {
            clipCacheValid = false;
            return false;
        }
        RECT wr = {};
        if (!GetWindowRect(target, &wr) || wr.right <= wr.left || wr.bottom <= wr.top) {
            clipCacheValid = false;
            return false;
        }
        const ClipRect winRc = ToClipRect(wr);
        const bool cacheHit = clipCacheValid && clipCacheHwnd == target && clipCacheMode == cfg.boundsMode &&
                              clipCacheWinRc == winRc && (DWORD)(now - clipCacheTick) < cfg.pollLockedMs;
        if (cacheHit) {
            r = { clipCacheOutRc.left, clipCacheOutRc.top, clipCacheOutRc.right, clipCacheOutRc.bottom };
            return true;
        }
        if (!QueryWindowClipRect(target, r)) {
            clipCacheValid = false;
            return false;
        }
        clipCacheHwnd  = target;
        clipCacheMode  = cfg.boundsMode;
        clipCacheWinRc = winRc;
        clipCacheOutRc = ToClipRect(r);
        clipCacheTick  = now;
        clipCacheValid = true;
        return true;
    }

    void ToggleQuickLock(bool forceMonitor = false) {
        if (quickLockActive) {
            ClearQuickLock();
            unlock.Reset();
            fgGrace.Reset();
            PollOnce();
            return;
        }

        const DWORD tickNow = GetTickCount();
        HWND fg = GetForegroundWindow();
        const ClipRect vscr = GetVirtualScreenClipRect();
        RECT r = {};
        const bool canLockWindow = !forceMonitor && fg && fg != hwnd && !IsDesktopOrShellWindow(fg) &&
                                   QueryWindowClipRect(fg, r) &&
                                   IsLockableWindowRect(ToClipRect(r), vscr, kMinQuickLockWidth, kMinQuickLockHeight);
        if (canLockWindow) {
            DWORD pid = 0; GetWindowThreadProcessId(fg, &pid);
            std::wstring label = pid ? LookupForegroundProcessName(fg, pid, tickNow, pidCache) : std::wstring();
            if (label.empty()) {
                wchar_t title[64] = {};
                if (GetWindowTextW(fg, title, 64) > 0) label = Trim(title);
            }
            if (label.size() > 22) { label.resize(21); label.push_back(L'\x2026'); }
            quickLockActive = true;
            quickLockMonitorMode = false;
            quickLockHwnd = fg;
            quickLockMon = nullptr;
            quickLockLabel = label;
        } else {
            POINT cp = {};
            HMONITOR hm = GetCursorPos(&cp) ? MonitorFromPoint(cp, MONITOR_DEFAULTTONEAREST) : nullptr;
            if (!hm && fg) hm = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
            if (!hm && hwnd) hm = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            if (!hm) return;
            quickLockActive = true;
            quickLockMonitorMode = true;
            quickLockHwnd = nullptr;
            quickLockMon = hm;
            quickLockLabel = Tr().quickLockMonitorLabel;
        }
        unlock.Reset();
        fgGrace.Reset();
        PollOnce();
    }

    void StopStepperRepeat() {
        if (repeatCtrl != ControlId::None && hwnd) KillTimer(hwnd, IDT_STEPPER);
        if (repeatDirty) { SaveConfig(); repeatDirty = false; }
        repeatCtrl = ControlId::None; repeatStarted = false;
    }

    void PollOnce() {
        const DWORD now = NowMonoMs();
        const DWORD tickNow = GetTickCount();
        HWND fg = GetForegroundWindow(); DWORD pid = 0; if (fg) GetWindowThreadProcessId(fg, &pid);
        const HWND prevFg = lastFgWnd;
        const bool prevWasAutoMatched = !lastFgName.empty() && !cfg.keywords.empty() && NameMatchesAny(lastFgName, cfg.keywords, cfg.exactMatch);
        if (fg != lastFgWnd || pid != lastFgPid || (pid && lastFgName.empty())) {
            lastFgWnd = fg; lastFgPid = pid;
            lastFgName = pid ? LookupForegroundProcessName(fg, pid, tickNow, pidCache) : std::wstring();
            if (prevWasAutoMatched && prevFg && prevFg != fg && !IsWindow(prevFg)) {
                BuildPidNameMap(pidCache, tickNow);
                SyncRunningNamesFromPidCache();
            } else if (pidCache.refreshSeq != lastRunningSyncSeq) {
                SyncRunningNamesFromPidCache();
            }
        }
        const std::wstring& pb = lastFgName;
        if (pb != rebuildCheckFor) { rebuildCheckFor = pb; autoRebuiltFor.clear(); }
        if (uiHydrated && IsShown() && !pb.empty() && pb != autoRebuiltFor) {
            bool needRebuild = false;
            for (size_t i = 0; i < rows.size(); ++i) {
                if (!rows[i].running) {
                    const std::vector<std::wstring> single = { rows[i].name };
                    if (NameMatchesAny(pb, single, cfg.exactMatch)) { needRebuild = true; break; }
                }
            }
            if (needRebuild) { autoRebuiltFor = pb; RebuildList(); }
        }

        const ClipRect vscr = GetVirtualScreenClipRect();

        if (quickLockActive && !quickLockMonitorMode) {
            if (!quickLockHwnd || !IsWindow(quickLockHwnd) || IsIconic(quickLockHwnd) || !IsWindowVisible(quickLockHwnd)) {
                ClearQuickLock();
                unlock.Reset();
                fgGrace.Reset();
            }
        }

        const DWORD selfPid = GetCurrentProcessId();
        const bool fgIsSelfOrShell = !fg || fg == hwnd || pid == selfPid || IsDesktopOrShellWindow(fg);
        const bool rawAutoMatch    = cfg.enabled && !cfg.keywords.empty() && !fgIsSelfOrShell &&
                                     NameMatchesAny(pb, cfg.keywords, cfg.exactMatch);
        if (rawAutoMatch) lastMatchedFgName = pb;
        const bool quickLockOwnedPopup = quickLockActive && !quickLockMonitorMode && IsOwnedByQuickLock(fg, quickLockHwnd);
        const bool rawQuickMatch = quickLockActive && (quickLockMonitorMode || (fg != nullptr && (fg == quickLockHwnd || quickLockOwnedPopup)));
        const bool rawTarget     = quickLockActive ? rawQuickMatch : rawAutoMatch;

        FgGraceResult grace = { false, true };
        if (quickLockActive || (cfg.enabled && !cfg.keywords.empty())) grace = fgGrace.Update(rawTarget, now, kFgLeaveGraceMs);
        else fgGrace.Reset();

        if (quickLockActive && !quickLockMonitorMode && !grace.effectiveTarget) {
            ClearQuickLock();
            unlock.Reset();
            if (cfg.enabled && !cfg.keywords.empty() && !fgIsSelfOrShell && NameMatchesAny(pb, cfg.keywords, cfg.exactMatch)) {
                lastMatchedFgName = pb;
                grace = fgGrace.Update(true, now, kFgLeaveGraceMs);
            }
        }

        fgMatch = grace.effectiveTarget;
        if (rawAutoMatch) lastMatchedHwnd = fg;
        else if (!fgMatch && lastMatchedHwnd && !IsWindow(lastMatchedHwnd)) {
            BuildPidNameMap(pidCache, tickNow);
            SyncRunningNamesFromPidCache();
            lastMatchedHwnd = nullptr;
        }

        RECT targetRect = {};
        HWND clipHwnd = nullptr;
        bool windowLockable = true;
        if (quickLockActive) {
            if (quickLockMonitorMode) {
                MONITORINFO mi = {}; mi.cbSize = sizeof(mi);
                if (quickLockMon && GetMonitorInfoW(quickLockMon, &mi) &&
                    IsLockableWindowRect(ToClipRect(mi.rcMonitor), vscr, kMinQuickLockWidth, kMinQuickLockHeight)) {
                    targetRect = mi.rcMonitor;
                } else {
                    ClearQuickLock(); unlock.Reset(); fgGrace.Reset(); fgMatch = false; windowLockable = false;
                }
            } else if (quickLockOwnedPopup) {
                /* 附属模态对话框/弹窗取得前台：暂停裁剪以免卡住弹窗，但不退出快速锁定 */
                windowLockable = false;
            } else if (rawQuickMatch) {
                clipHwnd = quickLockHwnd;
                windowLockable = QueryCachedWindowClipRect(clipHwnd, targetRect, now) &&
                                 IsLockableWindowRect(ToClipRect(targetRect), vscr, kMinQuickLockWidth, kMinQuickLockHeight);
            } else {
                windowLockable = locked && lastLockedRect.Valid();
                if (windowLockable) {
                    targetRect = { lastLockedRect.left, lastLockedRect.top, lastLockedRect.right, lastLockedRect.bottom };
                    clipHwnd = lastLockedHwnd;
                }
            }
        } else if (rawAutoMatch) {
            clipHwnd = fg;
            windowLockable = QueryCachedWindowClipRect(clipHwnd, targetRect, now) &&
                             IsLockableWindowRect(ToClipRect(targetRect), vscr, kMinAutoLockWidth, kMinAutoLockHeight);
        } else if (fgMatch) {
            windowLockable = locked && lastLockedRect.Valid();
            if (windowLockable) {
                targetRect = { lastLockedRect.left, lastLockedRect.top, lastLockedRect.right, lastLockedRect.bottom };
                clipHwnd = lastLockedHwnd;
            }
        } else {
            clipCacheValid = false;
        }

        bool hkHeld = false, latched = false;
        if ((!quickLockActive && (!cfg.enabled || cfg.keywords.empty())) || (rawTarget && !windowLockable)) unlock.Reset();
        else if (fgMatch || unlock.Unlocked()) {
            const bool hotDown  = IsHotkeyDown(cfg.hotkeyMods, cfg.hotkeyVk);
            const bool leftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            bool inTgt = false;
            if (fgMatch && leftDown && unlock.Unlocked()) {
                POINT cp = {};
                if (GetCursorPos(&cp)) {
                    if (quickLockActive && quickLockMonitorMode) inTgt = PtInRect(&targetRect, cp) != FALSE;
                    else if (clipHwnd) inTgt = IsCursorInTargetWindow(clipHwnd, cp);
                }
            }
            hkHeld = unlock.Update(hotDown, leftDown, fgMatch, inTgt, now);
            latched = unlock.Latched();
        }

        const std::wstring& evalFg = (!quickLockActive && !rawAutoMatch && fgMatch && !lastMatchedFgName.empty()) ? lastMatchedFgName : pb;
        const bool evalHit = evalCacheValid &&
                             lastEvalEnabled == cfg.enabled &&
                             lastEvalHkHeld == hkHeld &&
                             lastEvalLatched == latched &&
                             lastEvalHkMods == cfg.hotkeyMods &&
                             lastEvalHkVk == cfg.hotkeyVk &&
                             lastEvalExact == cfg.exactMatch &&
                             lastEvalEn == IsEn() &&
                             lastEvalQuickLock == quickLockActive &&
                             lastEvalLockable == windowLockable &&
                             lastEvalFg == evalFg &&
                             lastEvalQuickLabel == quickLockLabel;
        GuidanceOutput nextStorage;
        if (!evalHit) {
            nextStorage = EvaluateRef(cfg.enabled, cfg.keywords, runningNames, evalFg, hkHeld, latched,
                                      cfg.hotkeyMods, cfg.hotkeyVk, cfg.exactMatch, IsEn(),
                                      quickLockActive, quickLockLabel, windowLockable);
            evalCacheValid     = true;
            lastEvalEnabled    = cfg.enabled;
            lastEvalHkHeld     = hkHeld;
            lastEvalLatched    = latched;
            lastEvalHkMods     = cfg.hotkeyMods;
            lastEvalHkVk       = cfg.hotkeyVk;
            lastEvalExact      = cfg.exactMatch;
            lastEvalEn         = IsEn();
            lastEvalQuickLock  = quickLockActive;
            lastEvalLockable   = windowLockable;
            lastEvalFg         = evalFg;
            lastEvalQuickLabel = quickLockLabel;
        }
        const GuidanceOutput& next = evalHit ? guidance : nextStorage;

        const ClipRect newClip = ToClipRect(targetRect);
        if (next.state == UiState::Locked) {
            if (rawTarget && windowLockable && newClip.Valid()) {
                const bool boundsOrTargetChanged =
                    (clipHwnd != lastLockedHwnd) || (quickLockMonitorMode != lastLockedMonMode) || (newClip != lastLockedRect);
                if (ShouldReapplyClipTick(locked, boundsOrTargetChanged, now, lastClipTick, cfg.pollLockedMs)) {
                    bool onFrame = false; POINT cp = {}; RECT wr = {};
                    if (!quickLockMonitorMode && clipHwnd && cfg.boundsMode == LockBoundsMode::ClientArea &&
                        GetCursorPos(&cp) && !(cp.x >= targetRect.left && cp.x < targetRect.right && cp.y >= targetRect.top && cp.y < targetRect.bottom))
                        onFrame = GetWindowRect(clipHwnd, &wr) && cp.x >= wr.left && cp.x < wr.right && cp.y >= wr.top && cp.y < wr.bottom;
                    const bool mDown = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON) | GetAsyncKeyState(VK_MBUTTON)) & 0x8000) != 0;
                    if (ShouldApplyClip(mDown, onFrame)) {
                        RECT cur = {};
                        if (!GetClipCursor(&cur) || ToClipRect(cur) != newClip) ClipCursor(&targetRect);
                        lastClipTick = now;
                        lastLockedHwnd = clipHwnd;
                        lastLockedMonMode = quickLockMonitorMode;
                        lastLockedRect = newClip;
                    }
                    locked = true;
                }
            } else if (!windowLockable && locked) {
                ClipCursor(nullptr);
                locked = false; lastClipTick = 0; lastLockedHwnd = nullptr; lastLockedRect = {};
            }
        } else {
            if (locked && (next.state == UiState::Disabled || next.state == UiState::NoTarget ||
                           next.state == UiState::TempUnlock || !windowLockable || grace.leftLong)) {
                ClipCursor(nullptr);
                locked = false; lastClipTick = 0; lastLockedHwnd = nullptr; lastLockedRect = {};
            }
            if (next.state == UiState::TempUnlock && fgMatch) {
                RECT cur = {};
                if (GetClipCursor(&cur) && IsClipRectRestricted(ToClipRect(cur), vscr)) ClipCursor(nullptr);
            }
        }

        if (feedbackReady) {
            const FeedbackEvent fev = ClassifyFeedbackTransition(lastFeedbackState, next.state, lastFeedbackQuickLock,
                                                                 quickLockActive, quickLockMonitorMode);
            if (fev != FeedbackEvent::None && (cfg.showToast || cfg.playSound)) {
                const int idx = (int)fev - 1;
                if (idx >= 0 && idx < 7) {
                    std::wstring msg = Tr().toastMsgs[idx];
                    if (fev == FeedbackEvent::QuickLocked && !quickLockLabel.empty()) msg += L" · " + quickLockLabel;
                    HMONITOR anchorMon = (quickLockActive && quickLockMonitorMode) ? quickLockMon
                                       : (fev == FeedbackEvent::QuickUnlocked && lastFeedbackQuickMon) ? lastFeedbackQuickMon
                                       : nullptr;
                    HWND anchor = anchorMon ? nullptr
                                : ((quickLockActive && !quickLockMonitorMode && quickLockHwnd) ? quickLockHwnd : (fg ? fg : hwnd));
                    feedback.Notify(fev, msg, cfg.showToast, cfg.playSound, darkMode, anchor, dpi, IsEn(), anchorMon);
                }
            }
        }
        feedbackReady = true;
        lastFeedbackState = next.state;
        lastFeedbackQuickLock = quickLockActive;
        lastFeedbackQuickMon = (quickLockActive && quickLockMonitorMode) ? quickLockMon : nullptr;

        if (!evalHit) {
            const bool layChg = (nextStorage.hint.empty() != guidance.hint.empty()) || (nextStorage.warnHotkey != guidance.warnHotkey);
            const bool uiChg  = layChg || nextStorage.state != guidance.state || nextStorage.text != guidance.text ||
                                nextStorage.hint != guidance.hint || lastUiQuickLock != quickLockActive;
            guidance = std::move(nextStorage);
            lastUiQuickLock = quickLockActive;
            if (guidance.state != lastTrayState) { lastTrayState = guidance.state; tray.Update(lastTrayState); }
            if (layChg && IsShown()) { renderer.InvalidateAll(); RecomputeLayout(); }
            else if (uiChg) renderer.InvalidateTab(ActiveTab::Lock);
            if (uiChg) Repaint();
        } else if (lastUiQuickLock != quickLockActive) {
            lastUiQuickLock = quickLockActive;
            renderer.InvalidateTab(ActiveTab::Lock);
            Repaint();
        }
        UpdateTimerInterval();
    }

    HotkeyRegStatus EndHotkeyCapture() {
        capture.Cancel(); captureTarget = 0; capturePreview.clear();
        if (GetCapture() == hwnd) ReleaseCapture();
        const HotkeyRegStatus rs = SyncGlobalHotkeys();
        UpdateTimerInterval(); Repaint();
        return rs;
    }

    void StartHotkeyCapture(int tgt) {
        StopStepperRepeat(); searchFocused = false; captureTarget = tgt;
        bool init[256]; SnapshotKeys(init); capture.Start(init); capturePreview.clear();
        if (hwnd) {
            UnregisterHotKey(hwnd, ID_HOTKEY_TOGGLE);
            UnregisterHotKey(hwnd, ID_HOTKEY_QUICKLOCK);
            SetCapture(hwnd);
        }
        UpdateTimerInterval(); Repaint();
    }

    void HotkeyTick() {
        if (!capture.Active()) return;
        if (GetCapture() != hwnd) { EndHotkeyCapture(); return; }
        bool down[256]; SnapshotKeys(down); UINT m = 0, v = 0;
        if (capture.Tick(down, m, v)) {
            const int tgt = captureTarget;
            const HotkeyBinding uHk = { cfg.hotkeyMods, cfg.hotkeyVk };
            const HotkeyBinding tHk = { cfg.toggleHotkeyMods, cfg.toggleHotkeyVk };
            const HotkeyBinding qHk = { cfg.quickLockHotkeyMods, cfg.quickLockHotkeyVk };
            if (tgt == 1) {
                if (FindHotkeyConflict(HotkeySlot::Unlock, m, v, uHk, tHk, qHk) != HotkeySlot::None) {
                    EndHotkeyCapture();
                    ShowNotice(Tr().toastHkConflict, false);
                    return;
                }
                cfg.hotkeyMods = m; cfg.hotkeyVk = v;
                EndHotkeyCapture();
                SaveConfig();
                renderer.InvalidateTab(ActiveTab::Lock);
                PollOnce();
            } else if (tgt == 2 || tgt == 3) {
                if (!v || !IsValidGlobalToggleVk(v)) {
                    EndHotkeyCapture();
                    ShowNotice(Tr().toastHkInvalid, false);
                    return;
                }
                const HotkeySlot slot = tgt == 2 ? HotkeySlot::Toggle : HotkeySlot::QuickLock;
                if (FindHotkeyConflict(slot, m, v, uHk, tHk, qHk) != HotkeySlot::None) {
                    EndHotkeyCapture();
                    ShowNotice(Tr().toastHkConflict, false);
                    return;
                }
                UINT& dstMods = tgt == 2 ? cfg.toggleHotkeyMods : cfg.quickLockHotkeyMods;
                UINT& dstVk   = tgt == 2 ? cfg.toggleHotkeyVk   : cfg.quickLockHotkeyVk;
                const UINT prevMods = dstMods, prevVk = dstVk;
                dstMods = m; dstVk = v;
                const HotkeyRegStatus rs = EndHotkeyCapture();
                const bool ok = tgt == 2 ? rs.toggleOk : rs.quickLockOk;
                if (!ok) {
                    dstMods = prevMods; dstVk = prevVk;
                    SyncGlobalHotkeys();
                    Repaint();
                    ShowNotice(Tr().toastHkRegFailed, true);
                    return;
                }
                SaveConfig();
                PollOnce();
            } else {
                EndHotkeyCapture();
            }
        } else if (capture.Active()) {
            std::wstring pv = (capture.PendingMods() || capture.PendingVk()) ? HotkeyText(capture.PendingMods(), capture.PendingVk(), IsEn()) : std::wstring();
            if (pv != capturePreview) { capturePreview = pv; Repaint(); }
        }
    }

    void ToggleVisibleRow(int vi) {
        if (vi < 0 || (size_t)vi >= visibleOrder.size()) return;
        const size_t ri = visibleOrder[(size_t)vi]; if (ri >= rows.size()) return;
        rowChecked[ri] = !rowChecked[ri];
        std::vector<std::wstring> names; names.reserve(rows.size()); bool rmOff = false;
        for (size_t i = 0; i < rows.size(); ++i) {
            names.push_back(rows[i].name);
            if ((i >= (size_t)runningCount || !rows[i].running) && !rowChecked[i]) rmOff = true;
        }
        cfg.keywords = MergeSelection(names, rowChecked, cfg.keywords);
        evalCacheValid = false;
        SaveConfig();
        if (rmOff) RebuildList(); else { UpdateVisibleOrder(); Repaint(); }
        PollOnce();
    }

    bool StepValue(ControlId id, bool sh, bool defer) {
        struct Meta { ControlId m, p; uint32_t* v; uint32_t st, sst, lo, hi; bool isHold; };
        const Meta tb[3] = { { ControlId::StepHoldMinus, ControlId::StepHoldPlus, &cfg.holdMs, 0, 0, kHoldMin, kHoldMax, true },
                             { ControlId::StepPollLockMinus, ControlId::StepPollLockPlus, &cfg.pollLockedMs, 5, 10, kPollLockedMin, kPollLockedMax, false },
                             { ControlId::StepPollIdleMinus, ControlId::StepPollIdlePlus, &cfg.pollIdleMs, 10, 50, kPollIdleMin, kPollIdleMax, false } };
        for (const auto& e : tb) {
            if (id != e.m && id != e.p) continue;
            const int dir = id == e.p ? 1 : -1;
            const uint32_t n = e.isHold ? StepHoldMs(*e.v, dir, sh, e.lo, e.hi) : StepAdjust(*e.v, dir, e.st, e.sst, sh, e.lo, e.hi);
            if (n == *e.v) return false;
            *e.v = n; if (e.isHold) { unlock.SetHoldMs(n); renderer.InvalidateTab(ActiveTab::Lock); }
            if (defer) repeatDirty = true; else SaveConfig();
            UpdateTimerInterval(); Repaint(); return true;
        }
        return false;
    }

    void SwitchTab(ActiveTab next) {
        if (tab == next) return;
        if (capture.Active()) EndHotkeyCapture();
        StopStepperRepeat(); searchFocused = false; tab = next;
        pressCtrl = ControlId::None; pressRow = -1; hoverQuickLock = false; pressQuickLock = false;
        if (showFocusRing) focusCtrl = tab == ActiveTab::Lock ? ControlId::TabLock : ControlId::TabSettings;
        RecomputeLayout(); RefreshHover(); KickAnim(true);
    }

    bool IsDisabled(ControlId id) const {
        return (id == ControlId::BtnClear && cfg.keywords.empty())
            || (id == ControlId::BtnConfigReset && cfgLoc.kind == ConfigPathKind::DefaultAppData)
            || (id == ControlId::StepHoldMinus && cfg.holdMs <= kHoldMin) || (id == ControlId::StepHoldPlus && cfg.holdMs >= kHoldMax)
            || (id == ControlId::StepPollLockMinus && cfg.pollLockedMs <= kPollLockedMin) || (id == ControlId::StepPollLockPlus && cfg.pollLockedMs >= kPollLockedMax)
            || (id == ControlId::StepPollIdleMinus && cfg.pollIdleMs <= kPollIdleMin) || (id == ControlId::StepPollIdlePlus && cfg.pollIdleMs >= kPollIdleMax);
    }

    void OpenConfigDirectory() {
        if (ConfigFileExistsInDir(cfgLoc.dirPath)) {
            const std::wstring arg = L"/select,\"" + cfgLoc.iniPath + L"\"";
            ShellExecuteW(hwnd, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
        } else {
            EnsureWritableDir(cfgLoc.dirPath);
            if (!cfgLoc.dirPath.empty())
                ShellExecuteW(hwnd, L"open", cfgLoc.dirPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }

    bool PickConfigFolder(std::wstring& outDir) {
        IFileOpenDialog* dlg = nullptr;
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) || !dlg)
            return false;
        DWORD opts = 0;
        if (SUCCEEDED(dlg->GetOptions(&opts)))
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        dlg->SetTitle(Tr().dlgPickConfigDir);
        if (!cfgLoc.dirPath.empty()) {
            IShellItem* initItem = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(cfgLoc.dirPath.c_str(), nullptr, IID_PPV_ARGS(&initItem))) && initItem) {
                dlg->SetFolder(initItem);
                initItem->Release();
            }
        }
        bool picked = false;
        if (SUCCEEDED(dlg->Show(hwnd))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                PWSTR rawPath = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &rawPath)) && rawPath) {
                    outDir = rawPath;
                    CoTaskMemFree(rawPath);
                    picked = !outDir.empty();
                }
                item->Release();
            }
        }
        dlg->Release();
        return picked;
    }

    HotkeyRegStatus ApplyLoadedConfig(const Settings& loaded) {
        cfg = loaded;
        const bool regOn = AutoStartIsOn();
        const std::wstring regPath = regOn ? AutoStartQueryPath() : std::wstring();
        const DWORD attr = regPath.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(regPath.c_str());
        const bool regExists = (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
        const AutoStartSyncPlan plan = PlanAutoStartSync(regOn, regPath, regExists, exePath, cfg.autoStart);
        cfg.autoStart = plan.effectiveAutoStart;

        unlock.SetHoldMs(cfg.holdMs);
        if (!cfg.enabled) { ClearQuickLock(); unlock.Reset(); fgGrace.Reset(); }
        clipCacheValid = false;
        evalCacheValid = false;
        if (!cfg.showToast) feedback.HideToastNow();
        if (!cfg.playSound) feedback.StopAudio();

        SetWindowTextW(hwnd, Tr().appTitle);
        tray.SetLang(IsEn()); tray.Update(lastTrayState);
        if (quickLockActive && quickLockMonitorMode) quickLockLabel = Tr().quickLockMonitorLabel;
        ApplyThemeChrome();
        const HotkeyRegStatus rs = SyncGlobalHotkeys();
        if (uiHydrated) RebuildList();
        PollOnce();
        KickAnim(false);
        return rs;
    }

    void SwitchConfigTo(const std::wstring& targetDir) {
        const std::wstring appDataDir = GetDefaultConfigDir();
        const std::wstring normTarget = NormalizeConfigDir(targetDir);
        const std::wstring effDir     = normTarget.empty() ? appDataDir : normTarget;
        if (effDir.empty()) { ShowNotice(Tr().toastConfigUnwritable, true); return; }

        const bool sameDir = PathsEqualIgnoreCase(effDir, cfgLoc.dirPath);
        if (sameDir && (!normTarget.empty() || cfgLoc.kind == ConfigPathKind::DefaultAppData)) return;
        if (!EnsureWritableDir(effDir)) { ShowNotice(Tr().toastConfigUnwritable, true); return; }

        bool loadIfTargetExists = false;
        if (!sameDir && ConfigFileExistsInDir(effDir)) {
            const int ans = MessageBoxW(hwnd, Tr().dlgConfigExistsBody, Tr().dlgConfigExistsTitle,
                                        MB_YESNOCANCEL | MB_ICONQUESTION);
            if (ans == IDCANCEL) return;
            loadIfTargetExists = (ans == IDYES);
        }

        Settings nextCfg;
        const SwitchConfigDirResult res = SwitchConfigDirectory(
            exeDir, appDataDir, cfgLoc.iniPath, normTarget, loadIfTargetExists, cfg, nextCfg);
        if (!res.ok) {
            ShowNotice(Tr().toastConfigUnwritable, true);
            return;
        }

        cfgLoc  = res.loc;
        iniPath = cfgLoc.iniPath;
        if (res.loadedExisting) {
            const HotkeyRegStatus rs = ApplyLoadedConfig(nextCfg);
            if (!rs.toggleOk || !rs.quickLockOk) ShowNotice(Tr().toastHkRegFailed, true);
            else ShowNotice(Tr().toastConfigLoaded, false);
        } else {
            ShowNotice(normTarget.empty() ? Tr().toastConfigReset : Tr().toastConfigMoved, false);
        }
        renderer.InvalidateAll();
        RecomputeLayout();
        RefreshHover();
        Repaint();
    }

    void Activate(ControlId id, int rowIdx, bool sh) {
        if (id != ControlId::SearchBox && id != ControlId::SearchClear) searchFocused = false;
        switch (id) {
        case ControlId::TabLock:     SwitchTab(ActiveTab::Lock); break;
        case ControlId::TabSettings: SwitchTab(ActiveTab::Settings); break;
        case ControlId::MasterSwitch:
            cfg.enabled = !cfg.enabled;
            if (!cfg.enabled || quickLockActive) { ClearQuickLock(); unlock.Reset(); fgGrace.Reset(); }
            SaveConfig(); renderer.InvalidateTab(ActiveTab::Lock); PollOnce(); KickAnim(false); Repaint(); break;
        case ControlId::SearchBox:   searchFocused = true; Repaint(); break;
        case ControlId::SearchClear: searchQuery.clear(); searchFocused = true; UpdateVisibleOrder(); Repaint(); break;
        case ControlId::ProcRow:     ToggleVisibleRow(rowIdx); break;
        case ControlId::ProcList:    if (selectedRow >= 0) ToggleVisibleRow(selectedRow); break;
        case ControlId::BtnRefresh:  RebuildList(); PollOnce(); break;
        case ControlId::BtnAddFile: {
            wchar_t buf[4096] = {};
            OPENFILENAMEW ofn = {};
            ofn.lStructSize  = sizeof(ofn);
            ofn.hwndOwner    = hwnd;
            ofn.lpstrFilter  = Tr().dlgFilter;
            ofn.nFilterIndex = 1;
            ofn.lpstrFile    = buf;
            ofn.nMaxFile     = _countof(buf);
            ofn.lpstrTitle   = Tr().dlgTitle;
            ofn.Flags        = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&ofn)) {
                std::wstring kw = Trim(FileNameNoExt(buf));
                if (!kw.empty() && IndexOfName(cfg.keywords, kw) < 0) { cfg.keywords.push_back(kw); SaveConfig(); }
                RebuildList(); PollOnce();
            }
            break;
        }
        case ControlId::BtnClear:
            if (!cfg.keywords.empty() && MessageBoxW(hwnd, Tr().clearMsg, Tr().clearTitle, MB_YESNO | MB_ICONQUESTION) == IDYES) {
                cfg.keywords.clear(); unlock.Reset(); if (focusCtrl == ControlId::BtnClear) focusCtrl = ControlId::BtnAddFile;
                SaveConfig(); RebuildList(); PollOnce();
            }
            break;
        case ControlId::HotkeyBtn: case ControlId::ToggleHotkeyBtn: case ControlId::QuickLockHotkeyBtn:
            if (capture.Active()) EndHotkeyCapture();
            else StartHotkeyCapture(id == ControlId::HotkeyBtn ? 1 : (id == ControlId::ToggleHotkeyBtn ? 2 : 3));
            break;
        case ControlId::ToggleHotkeyClear:
            cfg.toggleHotkeyMods = 0; cfg.toggleHotkeyVk = 0; SaveConfig(); SyncGlobalHotkeys(); Repaint(); break;
        case ControlId::QuickLockHotkeyClear:
            cfg.quickLockHotkeyMods = 0; cfg.quickLockHotkeyVk = 0; SaveConfig(); SyncGlobalHotkeys(); Repaint(); break;
        case ControlId::ThemeDark: case ControlId::ThemeLight: case ControlId::ThemeSystem: {
            const ThemeMode tm = (ThemeMode)((int)id - (int)ControlId::ThemeDark);
            if (cfg.theme != tm) { cfg.theme = tm; SaveConfig(); renderer.InvalidateAll(); ApplyThemeChrome(); KickAnim(false); Repaint(); }
            break;
        }
        case ControlId::LangZh: case ControlId::LangEn: {
            const LangMode lm = (LangMode)((int)id - (int)ControlId::LangZh);
            if (cfg.lang != lm) {
                cfg.lang = lm; SaveConfig();
                SetWindowTextW(hwnd, Tr().appTitle);
                tray.SetLang(IsEn()); tray.Update(lastTrayState);
                if (quickLockActive && quickLockMonitorMode) quickLockLabel = Tr().quickLockMonitorLabel;
                if (uiHydrated) RebuildList();
                renderer.InvalidateAll(); PollOnce(); RecomputeLayout(); KickAnim(false); Repaint();
            }
            break;
        }
        case ControlId::BoundsVisible: case ControlId::BoundsWhole: case ControlId::BoundsClient: {
            const LockBoundsMode bm = (LockBoundsMode)((int)id - (int)ControlId::BoundsVisible);
            if (cfg.boundsMode != bm) { cfg.boundsMode = bm; clipCacheValid = false; SaveConfig(); PollOnce(); KickAnim(false); Repaint(); }
            break;
        }
        case ControlId::SwExactMatch: case ControlId::SwRemember: case ControlId::SwAutoStart: case ControlId::SwStartMin:
        case ControlId::SwCloseToTray: case ControlId::SwShowToast: case ControlId::SwPlaySound: {
            const int idx = (int)id - (int)ControlId::SwExactMatch + 1;
            bool* p = SwPtr(idx);
            if (id == ControlId::SwAutoStart) { if (AutoStartSet(exePath, !*p)) { *p = !*p; SaveConfig(); } }
            else {
                *p = !*p; SaveConfig();
                if (id == ControlId::SwExactMatch) { if (uiHydrated) RebuildList(); renderer.InvalidateTab(ActiveTab::Lock); PollOnce(); }
                else if (id == ControlId::SwShowToast && !cfg.showToast) feedback.HideToastNow();
                else if (id == ControlId::SwPlaySound && !cfg.playSound) feedback.StopAudio();
            }
            KickAnim(false); Repaint(); break;
        }
        case ControlId::BtnConfigOpen:   OpenConfigDirectory(); break;
        case ControlId::BtnConfigChange: {
            std::wstring picked;
            if (PickConfigFolder(picked)) SwitchConfigTo(picked);
            break;
        }
        case ControlId::BtnConfigReset:
            if (cfgLoc.kind != ConfigPathKind::DefaultAppData) SwitchConfigTo(L"");
            break;
        default: if (IsStepperControl(id)) StepValue(id, sh, false); break;
        }
    }

    void ScrollBy(float dy) {
        float& tgt = tab == ActiveTab::Lock ? listScrollTgt : setScrollTgt;
        const float next = ClampScroll(tgt + dy, tab == ActiveTab::Lock ? layout.listContentH : layout.settingsContentH,
                                       tab == ActiveTab::Lock ? layout.listViewport.Height() : layout.settingsViewport.Height());
        if (next != tgt) { tgt = next; KickAnim(false); RefreshHover(); Repaint(); }
    }

    void PasteSearchQuery() {
        if (!OpenClipboard(hwnd)) return;
        if (HANDLE hData = GetClipboardData(CF_UNICODETEXT)) {
            if (const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(hData))) {
                bool changed = false;
                for (const wchar_t* p = text; *p && searchQuery.size() < 48; ++p) {
                    const wchar_t ch = *p;
                    if (ch == L'\r' || ch == L'\n') break;
                    if (ch >= 32 && ch != 127) { searchQuery.push_back(ch); changed = true; }
                }
                GlobalUnlock(hData);
                if (changed) { UpdateVisibleOrder(); Repaint(); }
            }
        }
        CloseClipboard();
    }

    void MinimizeToTray() {
        if (capture.Active()) EndHotkeyCapture();
        if (hwnd) KillTimer(hwnd, IDT_WARM);
        StopStepperRepeat(); StopAnimTimer(); searchFocused = false;
        hoverQuickLock = false; pressQuickLock = false; clipCacheValid = false; SyncAnimInstant();
        ShowWindow(hwnd, SW_HIDE); tray.Add(lastTrayState);
        renderer.Shutdown(true); UnloadWinmm(); UnloadDwmApi(); feedback.ReleaseDormantResources();
        std::vector<ProcEntry>().swap(rows); std::vector<bool>().swap(rowChecked); std::vector<size_t>().swap(visibleOrder);
        uiHydrated = false; TrimDormantMemory();
    }

    void ShowFromTray() {
        RefreshMonitorHz(); ApplyThemeChrome();
        if (!uiHydrated) RebuildList();
        SyncAnimInstant(); ShowWindow(hwnd, SW_SHOW); ShowWindow(hwnd, SW_RESTORE); SetForegroundWindow(hwnd);
        Repaint(); UpdateWindow(hwnd); SetTimer(hwnd, IDT_WARM, 90, nullptr);
    }

    RenderModel MakeModel() const {
        return { darkMode, tab, &layout, &cfg, &guidance, &anim, captureTarget, capturePreview, searchQuery,
                 searchFocused, &rows, &rowChecked, &visibleOrder, runningCount,
                 hoverCtrl, pressCtrl, focusCtrl, showFocusRing, hoverRow, pressRow, selectedRow, listScrollY, settingsScrollY,
                 quickLockActive, hoverQuickLock, pressQuickLock, &cfgLoc };
    }

    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
        if (msgTaskbarCreated && msg == msgTaskbarCreated) { tray.OnTaskbarCreated(lastTrayState); return 0; }
        switch (msg) {
        case WM_CREATE: {
            static auto getDpi = GetProc<UINT(WINAPI*)(HWND)>(L"user32.dll", "GetDpiForWindow");
            if (getDpi) if (UINT d = getDpi(hwnd)) dpi = (int)d;
            RefreshMonitorHz(); renderer.Attach(hwnd, (float)dpi); ApplyThemeChrome(); SyncAnimInstant();
            tray.Init(hwnd, hIconSml ? hIconSml : hIconBig, IsEn());
            feedback.Init(hInst, hwnd, IDT_AUDIO_UNLOAD);
            const HotkeyRegStatus rs = SyncGlobalHotkeys();
            startupHkRegFailed = !rs.toggleOk || !rs.quickLockOk;
            fgHook      = SetWinEventHook(EVENT_SYSTEM_FOREGROUND,    EVENT_SYSTEM_FOREGROUND,    nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
            desktopHook = SetWinEventHook(EVENT_SYSTEM_DESKTOPSWITCH, EVENT_SYSTEM_DESKTOPSWITCH, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
            RecomputeLayout();
            if (cfg.startMinimized) {
                BuildPidNameMap(pidCache, GetTickCount());
                SyncRunningNamesFromPidCache();
            } else RebuildList();
            PollOnce(); return 0;
        }
        case WM_HOTKEY:
            if (capture.Active()) return 0;
            if ((int)wp == ID_HOTKEY_TOGGLE) Activate(ControlId::MasterSwitch, -1, false);
            else if ((int)wp == ID_HOTKEY_QUICKLOCK) ToggleQuickLock(false);
            return 0;
        case WM_DISPLAYCHANGE: RefreshMonitorHz(); clipCacheValid = false; return 0;
        case WM_WINDOWPOSCHANGED: RefreshMonitorHz(false); break;
        case WM_SETTINGCHANGE:
            if (cfg.theme == ThemeMode::System && lp && _wcsicmp((const wchar_t*)lp, L"ImmersiveColorSet") == 0) { renderer.InvalidateAll(); ApplyThemeChrome(); Repaint(); }
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); renderer.Render(hwnd, hdc, MakeModel()); EndPaint(hwnd, &ps); return 0; }
        case WM_PRINTCLIENT: renderer.Render(hwnd, (HDC)wp, MakeModel()); return 0;
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED && LOWORD(lp) > 0 && HIWORD(lp) > 0) {
                winW = PxToDip(LOWORD(lp)); winH = PxToDip(HIWORD(lp));
                renderer.Resize(LOWORD(lp), HIWORD(lp)); RecomputeLayout(); Repaint();
            }
            return 0;
        case WM_GETMINMAXINFO: {
            LPMINMAXINFO mmi = reinterpret_cast<LPMINMAXINFO>(lp);
            RECT r = { 0, 0, SF(ui_geom::kWinWidth), SF(ui_geom::kWinMinHeight) };
            AdjustWindowRectDpi(&r, (DWORD)GetWindowLongW(hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongW(hwnd, GWL_EXSTYLE), (UINT)dpi);
            mmi->ptMinTrackSize.x = mmi->ptMaxTrackSize.x = r.right - r.left; mmi->ptMinTrackSize.y = r.bottom - r.top; return 0;
        }
        case WM_NCHITTEST: {
            LRESULT ht = DefWindowProcW(hwnd, msg, wp, lp);
            return (ht == HTLEFT || ht == HTRIGHT) ? HTBORDER : (ht == HTTOPLEFT || ht == HTTOPRIGHT) ? HTTOP : (ht == HTBOTTOMLEFT || ht == HTBOTTOMRIGHT) ? HTBOTTOM : ht;
        }
        case WM_DPICHANGED: {
            if (HIWORD(wp) > 0 && (int)HIWORD(wp) != dpi) { dpi = (int)HIWORD(wp); renderer.SetDpi((float)dpi); if (uiHydrated) RebuildList(); }
            RefreshMonitorHz(); RECT rc = { 0, 0, SF(ui_geom::kWinWidth), SF(winH) };
            AdjustWindowRectDpi(&rc, (DWORD)GetWindowLongW(hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongW(hwnd, GWL_EXSTYLE), (UINT)dpi);
            const RECT* s = reinterpret_cast<const RECT*>(lp);
            SetWindowPos(hwnd, nullptr, s ? s->left : 0, s ? s->top : 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOZORDER | SWP_NOACTIVATE);
            SetTimer(hwnd, IDT_WARM, 90, nullptr); return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                SetCursor(LoadCursorW(nullptr, hoverCtrl == ControlId::SearchBox ? IDC_IBEAM
                    : ((hoverQuickLock || (hoverCtrl != ControlId::None && !IsDisabled(hoverCtrl))) ? IDC_HAND : IDC_ARROW)));
                return TRUE;
            }
            break;
        case WM_MOUSEMOVE: {
            if (!trackingMouse) { TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hwnd, 0 }; TrackMouseEvent(&t); trackingMouse = true; }
            const bool qlHit = HitTestQuickLockPill(PxToDip(GET_X_LPARAM(lp)), PxToDip(GET_Y_LPARAM(lp)));
            int row = -1; ControlId hit = qlHit ? ControlId::None : HitTest(lp, row);
            if (hit != hoverCtrl || row != hoverRow || qlHit != hoverQuickLock) {
                hoverCtrl = hit; hoverRow = row; hoverQuickLock = qlHit; Repaint();
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            trackingMouse = false;
            if (hoverCtrl != ControlId::None || hoverRow != -1 || hoverQuickLock) {
                hoverCtrl = ControlId::None; hoverRow = -1; hoverQuickLock = false; Repaint();
            }
            return 0;
        case WM_LBUTTONDBLCLK: case WM_LBUTTONDOWN: {
            const bool qlHit = HitTestQuickLockPill(PxToDip(GET_X_LPARAM(lp)), PxToDip(GET_Y_LPARAM(lp)));
            int row = -1; ControlId hit = qlHit ? ControlId::None : HitTest(lp, row);
            if (msg == WM_LBUTTONDBLCLK && !capture.Active() && hit == ControlId::ProcRow) return 0;
            showFocusRing = false;
            if (capture.Active()) { EndHotkeyCapture(); swallowNextUp = true; return 0; }
            if (qlHit) {
                hoverQuickLock = pressQuickLock = true;
                hoverCtrl = pressCtrl = ControlId::None; hoverRow = pressRow = -1; searchFocused = false;
                SetCapture(hwnd); Repaint(); return 0;
            }
            hoverQuickLock = pressQuickLock = false;
            hoverCtrl = pressCtrl = hit; hoverRow = pressRow = row;
            if (hit == ControlId::ProcRow) selectedRow = row;
            if (hit == ControlId::SearchBox) searchFocused = true; else if (hit != ControlId::SearchClear) searchFocused = false;
            if (IsStepperControl(hit)) { StepValue(hit, (GetKeyState(VK_SHIFT) & 0x8000) != 0, true); repeatCtrl = hit; repeatStarted = false; SetCapture(hwnd); SetTimer(hwnd, IDT_STEPPER, 350, nullptr); }
            else if (hit != ControlId::None) SetCapture(hwnd);
            Repaint(); return 0;
        }
        case WM_LBUTTONUP: {
            if (swallowNextUp) { swallowNextUp = false; return 0; }
            const bool wasStep = repeatCtrl != ControlId::None; StopStepperRepeat();
            const bool wasQl = pressQuickLock; pressQuickLock = false;
            const ControlId prs = pressCtrl; const int pRow = pressRow; pressCtrl = ControlId::None; pressRow = -1;
            if (GetCapture() == hwnd && !capture.Active()) ReleaseCapture();
            if (wasQl) {
                if (HitTestQuickLockPill(PxToDip(GET_X_LPARAM(lp)), PxToDip(GET_Y_LPARAM(lp)))) { ToggleQuickLock(true); RefreshHover(); }
            } else if (!wasStep && prs != ControlId::None) {
                int row = -1; ControlId hit = HitTest(lp, row);
                if (hit == prs && (hit != ControlId::ProcRow || row == pRow)) Activate(hit, row, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
            }
            Repaint(); return 0;
        }
        case WM_CAPTURECHANGED:
            StopStepperRepeat(); if (capture.Active() && (HWND)lp != hwnd) EndHotkeyCapture();
            pressQuickLock = false; pressCtrl = ControlId::None; pressRow = -1; Repaint(); return 0;
        case WM_MOUSEWHEEL: {
            if (capture.Active()) return 0;
            const short wd = GET_WHEEL_DELTA_WPARAM(wp); POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(hwnd, &pt);
            if (ControlId sb = HitTestStepperBox(layout, tab, PxToDip(pt.x), PxToDip(pt.y), settingsScrollY); sb != ControlId::None) {
                StepValue(wd > 0 ? sb : (ControlId)((int)sb - 1), (GetKeyState(VK_SHIFT) & 0x8000) != 0, false);
                return 0;
            }
            ScrollBy(-((float)wd / (float)WHEEL_DELTA) * 56.0f); return 0;
        }
        case WM_SYSKEYDOWN: case WM_SYSKEYUP: case WM_SYSCHAR: if (capture.Active()) return 0; break;
        case WM_CHAR:
            if (capture.Active()) return 0;
            if (tab == ActiveTab::Lock && searchFocused) {
                const wchar_t ch = (wchar_t)wp;
                if (ch == L'\b') { if (!searchQuery.empty()) { searchQuery.pop_back(); UpdateVisibleOrder(); Repaint(); } }
                else if (ch >= 32 && ch != 127 && searchQuery.size() < 48) { searchQuery.push_back(ch); UpdateVisibleOrder(); Repaint(); }
                return 0;
            }
            break;
        case WM_KEYDOWN: {
            if (capture.Active()) return 0;
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, sh = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (ctrl && wp == VK_OEM_COMMA) { SwitchTab(tab == ActiveTab::Lock ? ActiveTab::Settings : ActiveTab::Lock); return 0; }
            if (ctrl && wp == 'F' && tab == ActiveTab::Lock) { searchFocused = true; focusCtrl = ControlId::SearchBox; showFocusRing = false; Repaint(); return 0; }
            if (wp == VK_ESCAPE && tab == ActiveTab::Lock && (searchFocused || !searchQuery.empty())) {
                if (!searchQuery.empty()) { searchQuery.clear(); UpdateVisibleOrder(); } else searchFocused = false;
                Repaint(); return 0;
            }
            if (wp == VK_TAB) {
                showFocusRing = true; focusCtrl = NextFocusControl(tab, focusCtrl, sh, !cfg.keywords.empty(), !visibleOrder.empty());
                searchFocused = focusCtrl == ControlId::SearchBox;
                if (focusCtrl == ControlId::ProcList && selectedRow < 0 && !visibleOrder.empty()) selectedRow = 0;
                if (tab == ActiveTab::Settings) { setScrollTgt = EnsureSettingsControlVisible(layout, focusCtrl, setScrollTgt); KickAnim(false); }
                Repaint(); return 0;
            }
            if (searchFocused) {
                if (ctrl && wp == 'V') { PasteSearchQuery(); return 0; }
                if (wp == VK_DELETE || (ctrl && wp == VK_BACK)) {
                    if (!searchQuery.empty()) { searchQuery.clear(); UpdateVisibleOrder(); Repaint(); }
                    return 0;
                }
                if ((wp == VK_DOWN || wp == VK_RETURN) && !visibleOrder.empty()) {
                    searchFocused = false; showFocusRing = true; focusCtrl = ControlId::ProcList; selectedRow = 0;
                    listScrollTgt = EnsureRowVisible(layout, 0, listScrollTgt); KickAnim(false); Repaint();
                }
                return 0;
            }
            if ((wp == VK_SPACE || wp == VK_RETURN) && showFocusRing && focusCtrl != ControlId::None) { Activate(focusCtrl, selectedRow, sh); return 0; }
            if (wp == VK_UP || wp == VK_DOWN) {
                const int dir = wp == VK_DOWN ? 1 : -1;
                if (tab == ActiveTab::Lock && showFocusRing && focusCtrl == ControlId::ProcList && !visibleOrder.empty()) {
                    selectedRow = selectedRow < 0 ? 0 : selectedRow + dir;
                    if (selectedRow < 0) selectedRow = 0; else if (selectedRow >= (int)visibleOrder.size()) selectedRow = (int)visibleOrder.size() - 1;
                    listScrollTgt = EnsureRowVisible(layout, selectedRow, listScrollTgt); KickAnim(false); RefreshHover(); Repaint();
                } else ScrollBy((float)dir * 48.0f);
                return 0;
            }
            break;
        }
        case WM_TIMER:
            if (wp == IDT_POLL) { if (capture.Active()) HotkeyTick(); PollOnce(); }
            else if (wp == IDT_ANIM) TickAnimations();
            else if (wp == IDT_WARM) {
                KillTimer(hwnd, IDT_WARM);
                if (IsShown()) { if (!hWinmm) hWinmm = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); renderer.PreWarm(hwnd, MakeModel()); }
            } else if (wp == IDT_STEPPER) {
                if (repeatCtrl == ControlId::None || GetCapture() != hwnd) StopStepperRepeat();
                else { if (!repeatStarted) { repeatStarted = true; SetTimer(hwnd, IDT_STEPPER, 70, nullptr); } if (hoverCtrl == repeatCtrl) StepValue(repeatCtrl, (GetKeyState(VK_SHIFT) & 0x8000) != 0, true); }
            } else if (wp == IDT_AUDIO_UNLOAD) {
                KillTimer(hwnd, IDT_AUDIO_UNLOAD);
                feedback.UnloadAudio();
                if (!IsShown()) TrimDormantMemory();
            }
            return 0;
        case WM_TRAYICON:
            if (LOWORD(lp) == WM_LBUTTONDBLCLK) ShowFromTray(); else if (LOWORD(lp) == WM_RBUTTONUP) tray.ShowContextMenu(cfg.enabled, quickLockActive); return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == IDM_TRAY_SHOW) ShowFromTray(); else if (LOWORD(wp) == IDM_TRAY_EXIT) DestroyWindow(hwnd);
            else if (LOWORD(wp) == IDM_TRAY_ENABLE) Activate(ControlId::MasterSwitch, -1, false);
            else if (LOWORD(wp) == IDM_TRAY_QUICKLOCK) ToggleQuickLock(true); return 0;
        case WM_SYSCOMMAND:
            if (capture.Active() && ((wp & 0xFFF0) == SC_KEYMENU || (wp & 0xFFF0) == SC_CLOSE)) return 0;
            if ((wp & 0xFFF0) == SC_MINIMIZE) { MinimizeToTray(); return 0; } break;
        case WM_CLOSE:
            if (capture.Active()) { EndHotkeyCapture(); return 0; }
            if (cfg.closeToTray) MinimizeToTray(); else DestroyWindow(hwnd); return 0;
        case WM_ENDSESSION: if (wp && locked) { ClipCursor(nullptr); locked = false; } return 0;
        case WM_DESTROY:
            KillTimer(hwnd, IDT_WARM); KillTimer(hwnd, IDT_AUDIO_UNLOAD); StopStepperRepeat(); StopAnimTimer();
            UnregisterHotKey(hwnd, ID_HOTKEY_TOGGLE); UnregisterHotKey(hwnd, ID_HOTKEY_QUICKLOCK);
            if (fgHook) { UnhookWinEvent(fgHook); fgHook = nullptr; }
            if (desktopHook) { UnhookWinEvent(desktopHook); desktopHook = nullptr; }
            if (timerMs) { KillTimer(hwnd, IDT_POLL); timerMs = 0; }
            if (locked) { ClipCursor(nullptr); locked = false; }
            feedback.Shutdown(); tray.Destroy(); if (!cfg.rememberSelection) SaveConfig(false);
            renderer.Shutdown(false); UnloadWinmm(); UnloadDwmApi(); g_winEventApp = nullptr; PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    static void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD ev, HWND, LONG, LONG, DWORD, DWORD) {
        if ((ev == EVENT_SYSTEM_FOREGROUND || ev == EVENT_SYSTEM_DESKTOPSWITCH) && g_winEventApp && g_winEventApp->hwnd)
            g_winEventApp->PollOnce();
    }
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        AppState* app = nullptr;
        if (msg == WM_NCCREATE) {
            app = reinterpret_cast<AppState*>(reinterpret_cast<const CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app)); if (app) app->hwnd = hwnd;
        } else app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return app ? app->HandleMessage(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
    }
};
} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    if (auto f = GetProc<BOOL(WINAPI*)(DWORD)>(L"kernel32.dll", "SetDefaultDllDirectories")) f(LOAD_LIBRARY_SEARCH_SYSTEM32);
    HANDLE hMtx = CreateMutexW(nullptr, TRUE, MUTEX_NAME);
    if (hMtx && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMtx); if (HWND w = FindWindowW(APP_CLASS, nullptr)) PostMessageW(w, WM_COMMAND, IDM_TRAY_SHOW, 0); return 0;
    }
    const HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (auto f = GetProc<BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT)>(L"user32.dll", "SetProcessDpiAwarenessContext")) {
        if (!f(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) && !f(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE)) SetProcessDPIAware();
    } else SetProcessDPIAware();

    AppState app; g_winEventApp = &app; app.hInst = hInst; QueryPerformanceFrequency(&app.qpcFreq);
    if (HDC hdc = GetDC(nullptr)) { if (int d = GetDeviceCaps(hdc, LOGPIXELSX); d > 0) app.dpi = d; ReleaseDC(nullptr, hdc); }

    wchar_t pbuf[MAX_PATH * 2] = {}; GetModuleFileNameW(nullptr, pbuf, MAX_PATH * 2); app.exePath = pbuf;
    size_t sl = app.exePath.find_last_of(L'\\');
    app.exeDir  = NormalizeConfigDir(sl == std::wstring::npos ? L"" : app.exePath.substr(0, sl));
    app.cfgLoc  = ResolveConfigLocation(app.exeDir);
    app.iniPath = app.cfgLoc.iniPath;
    app.cfg     = LoadSettingsFromFile(app.iniPath); app.unlock.SetHoldMs(app.cfg.holdMs);
    const bool regOn = AutoStartIsOn();
    const std::wstring regPath = regOn ? AutoStartQueryPath() : std::wstring();
    const DWORD attr = regPath.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(regPath.c_str());
    const bool regExists = (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
    const AutoStartSyncPlan plan = PlanAutoStartSync(regOn, regPath, regExists, app.exePath, app.cfg.autoStart);
    app.cfg.autoStart = plan.effectiveAutoStart;
    if (plan.repairRegistryPath) AutoStartSet(app.exePath, true);
    if (plan.saveConfig) app.SaveConfig(false);

    app.hIconBig = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, 32, 32, 0);
    if (!app.hIconBig) app.hIconBig = CreateAppIcon(32, theme::AppIconAmber);
    app.hIconSml = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    if (!app.hIconSml) app.hIconSml = CreateAppIcon(16, theme::AppIconAmber);
    app.msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc = { sizeof(wc), CS_DBLCLKS, AppState::WndProc, 0, 0, hInst, app.hIconBig, LoadCursorW(nullptr, IDC_ARROW), nullptr, nullptr, APP_CLASS, app.hIconSml };
    if (!RegisterClassExW(&wc)) { g_winEventApp = nullptr; if (SUCCEEDED(comHr)) CoUninitialize(); return 1; }

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_THICKFRAME;
    RECT rc = { 0, 0, app.SF(ui_geom::kWinWidth), app.SF(ui_geom::kWinDefHeight) };
    AdjustWindowRectDpi(&rc, style, FALSE, 0, (UINT)app.dpi);
    HWND h = CreateWindowExW(0, APP_CLASS, app.Tr().appTitle, style, CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInst, &app);
    if (!h) { g_winEventApp = nullptr; if (SUCCEEDED(comHr)) CoUninitialize(); return 1; }

    app.tray.Add(app.lastTrayState);
    if (app.cfg.startMinimized) { TrimDormantMemory(); }
    else { ShowWindow(app.hwnd, SW_SHOW); UpdateWindow(app.hwnd); SetTimer(app.hwnd, IDT_WARM, 90, nullptr); }
    if (app.startupHkRegFailed) app.ShowNotice(app.Tr().toastHkRegFailed, true);

    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    g_winEventApp = nullptr;
    if (app.hIconBig) DestroyIcon(app.hIconBig); if (app.hIconSml) DestroyIcon(app.hIconSml);
    if (SUCCEEDED(comHr)) CoUninitialize(); return (int)m.wParam;
}
