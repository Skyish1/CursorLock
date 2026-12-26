/* CursorLock - ui/tray.cpp | 系统托盘 + 直通 ARGB 零掩码准星图标 */
#include "tray.h"
#include "theme.h"
#include "../core/i18n.h"
#include <shellapi.h>
#include <math.h>
#include <stdio.h>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")

namespace {
inline float Cov(float d, float r) { float t = r + 0.5f - d; return t <= 0 ? 0.0f : (t >= 1 ? 1.0f : t); }
struct TrayMeta { int slot, tipIdx; };
TrayMeta MetaFor(UiState s) {
    switch (s) {
    case UiState::Locked:           return { 0, 0 };
    case UiState::TempUnlock:       return { 2, 1 };
    case UiState::TargetNotRunning: return { 2, 2 };
    case UiState::Disabled:         return { 3, 3 };
    case UiState::NoTarget:         return { 3, 4 };
    default:                        return { 1, 5 };
    }
}
} // namespace

HICON CreateAppIcon(int size, COLORREF rgb) {
    HDC hdc = size > 0 ? GetDC(nullptr) : nullptr; if (!hdc) return nullptr;
    BITMAPV5HEADER bi = {}; bi.bV5Size = sizeof(bi); bi.bV5Width = size; bi.bV5Height = -size;
    bi.bV5Planes = 1; bi.bV5BitCount = 32; bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HBITMAP hCol = CreateDIBSection(hdc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, hdc);
    if (!hCol || !bits) { if (hCol) DeleteObject(hCol); return nullptr; }
    const float c = (size - 1) * 0.5f, rO = size * 0.455f, rw = size * 0.105f, rI = size * 0.175f;
    const DWORD col = ((DWORD)GetRValue(rgb) << 16) | ((DWORD)GetGValue(rgb) << 8) | GetBValue(rgb);
    DWORD* px = (DWORD*)bits;
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
        const float dx = x - c, dy = y - c, d = sqrtf(dx * dx + dy * dy);
        float a = Cov(d, rO) * (1.0f - Cov(d, rO - rw));
        if (float ad = Cov(d, rI); ad > a) a = ad;
        if (d <= rO) {
            float ah = Cov(fabsf(dy), size * 0.055f), av = Cov(fabsf(dx), size * 0.055f);
            float ac = (ah > av ? ah : av) * (1.0f - Cov(d, rO - rw * 0.5f));
            if (ac > a) a = ac;
        }
        BYTE al = (BYTE)(a * 255.0f + 0.5f);
        px[y * size + x] = al ? (((DWORD)al << 24) | col) : 0u;
    }
    std::vector<BYTE> mask((size_t)(((size + 15) / 16) * 2) * (size_t)size, 0);
    HBITMAP hM = CreateBitmap(size, size, 1, 1, mask.data());
    HICON hi = nullptr;
    if (hM) { ICONINFO ii = { TRUE, 0, 0, hM, hCol }; hi = CreateIconIndirect(&ii); DeleteObject(hM); }
    DeleteObject(hCol); return hi;
}

void TrayController::Init(HWND hwnd, HICON fb, bool english) {
    Destroy(); hwnd_ = hwnd; fallback_ = fb; english_ = english;
    const int sz = GetSystemMetrics(SM_CXSMICON), s = (sz >= 16 && sz <= 64) ? sz : 16;
    const COLORREF cols[4] = { theme::TrayOk, theme::TrayIdle, theme::TrayWarn, theme::TrayOff };
    for (int i = 0; i < 4; ++i) icons_[i] = CreateAppIcon(s, cols[i]);
}

void TrayController::Destroy() {
    Remove();
    for (auto& ic : icons_) if (ic) { DestroyIcon(ic); ic = nullptr; }
    hwnd_ = nullptr;
}

void TrayController::Sync(int op, UiState st) {
    NOTIFYICONDATAW nid = {}; nid.cbSize = sizeof(nid); nid.hWnd = hwnd_; nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_TIP | (op == 1 ? NIF_MESSAGE : 0u); nid.uCallbackMessage = WM_TRAYICON;
    const TrayMeta m = MetaFor(st);
    const auto& tr = i18n::Get(english_);
    nid.hIcon = icons_[m.slot] ? icons_[m.slot] : fallback_;
    swprintf_s(nid.szTip, _countof(nid.szTip), L"%s · %s", tr.appTitle, tr.trayTips[m.tipIdx]);
    if (Shell_NotifyIconW(op == 1 ? NIM_ADD : NIM_MODIFY, &nid) && op == 1) added_ = true;
}

void TrayController::Remove() {
    if (!added_ || !hwnd_) return;
    NOTIFYICONDATAW nid = {}; nid.cbSize = sizeof(nid); nid.hWnd = hwnd_; nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid); added_ = false;
}

void TrayController::ShowContextMenu(bool enabled, bool quickLockActive) {
    if (!hwnd_) return;
    const auto& tr = i18n::Get(english_);
    POINT pt; GetCursorPos(&pt); HMENU m = CreatePopupMenu(); if (!m) return;
    AppendMenuW(m, MF_STRING, IDM_TRAY_SHOW, tr.trayOpen);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | (enabled ? MF_CHECKED : 0u), IDM_TRAY_ENABLE, tr.trayEnable);
    AppendMenuW(m, MF_STRING, IDM_TRAY_QUICKLOCK, quickLockActive ? tr.quickLockExit : tr.quickLockEnter);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_TRAY_EXIT, tr.trayQuit);
    SetForegroundWindow(hwnd_);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0); DestroyMenu(m);
}
