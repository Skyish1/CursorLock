/* CursorLock - ui/renderer.h | 延迟加载 GDI+ + Apple G2 连续曲率 + 指针交换零卡顿过渡引擎 */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../core/guidance.h"
#include "../core/settings.h"
#include "../core/ui_state.h"
#include "config_io.h"
#include "proclist.h"
#include <windows.h>
#include <string>
#include <vector>

struct RenderAnimState {
    float tabPos = 0, themePos = 0, langPos = 0, boundsPos = 0, swPos[8] = { 1, 0, 1, 0, 0, 1, 1, 1 };
};

struct RenderModel {
    bool darkMode = true; ActiveTab tab = ActiveTab::Lock;
    const UiLayout* layout = nullptr; const Settings* cfg = nullptr;
    const GuidanceOutput* guidance = nullptr; const RenderAnimState* anim = nullptr;
    int captureTarget = 0; std::wstring capturePreview, searchQuery;
    bool searchFocused = false;
    const std::vector<ProcEntry>* rows = nullptr; const std::vector<bool>* rowChecked = nullptr;
    const std::vector<size_t>* visibleOrder = nullptr; int runningCount = 0;
    ControlId hoverCtrl = ControlId::None, pressCtrl = ControlId::None, focusCtrl = ControlId::None;
    bool showFocusRing = false; int hoverRow = -1, pressRow = -1, selectedRow = -1;
    float listScrollY = 0, settingsScrollY = 0;
    bool quickLockActive = false, hoverQuickLock = false, pressQuickLock = false;
    const ConfigLocation* cfgLoc = nullptr;
};

struct CachedFonts;

class UiRenderer {
public:
    UiRenderer() = default;
    ~UiRenderer();
    UiRenderer(const UiRenderer&) = delete;
    UiRenderer& operator=(const UiRenderer&) = delete;

    static void ApplyWin11Chrome(HWND hwnd, bool darkMode);
    static UiRect HeroQuickLockPillRect(const UiLayout& lay, bool quickLockActive, bool english);
    void Attach(HWND hwnd, float dpi) { hwnd_ = hwnd; if (dpi > 0) dpi_ = dpi; }
    bool EnsureReady(HWND hwnd, float dpi);
    void PreWarm(HWND hwnd, const RenderModel& model);
    void Shutdown(bool unloadGdipDll);
    void Resize(int pxW, int pxH);
    void SetDpi(float dpi);
    void InvalidateTab(ActiveTab t) { snapValid_[t == ActiveTab::Settings ? 1 : 0] = false; }
    void InvalidateAll()            { snapValid_[0] = snapValid_[1] = backValid_ = false; }
    void Render(HWND hwnd, HDC targetDc, const RenderModel& model);

private:
    struct DibSurface {
        HDC dc = nullptr; HBITMAP bmp = nullptr; HGDIOBJ old = nullptr; int w = 0, h = 0;
        bool Ensure(HWND hwnd, int pxW, int pxH);
        void Release();
    };
    bool PrepareFrame(HWND hwnd, const RenderModel& m, int& pxW, int& pxH);
    void PaintTab(DibSurface& dst, int tabIdx, float scale, const RenderModel& m);

    HWND hwnd_ = nullptr; ULONG_PTR gdipToken_ = 0; float dpi_ = 96.0f; CachedFonts* fonts_ = nullptr;
    DibSurface surf_[3]; /* 0:Lock快照  1:Settings快照  2:当前后备缓冲 */
    bool snapValid_[2] = {}, backValid_ = false, surfDark_ = true, surfEn_ = false;
    int  backTab_ = 0;
};
