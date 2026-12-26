/* CursorLock - ui/tray.h | 系统托盘管理 + ARGB 准星图标 */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../core/guidance.h"
#include <windows.h>
#include <string>

constexpr UINT WM_TRAYICON = WM_APP + 1, IDM_TRAY_SHOW = 3001, IDM_TRAY_EXIT = 3002, IDM_TRAY_ENABLE = 3003, IDM_TRAY_QUICKLOCK = 3004;
HICON CreateAppIcon(int size, COLORREF rgb);

class TrayController {
public:
    void Init(HWND hwnd, HICON fb, bool english);
    void SetLang(bool english)        { english_ = english; }
    void Destroy();
    void Add(UiState st)              { if (!added_ && hwnd_) Sync(1, st); }
    void Update(UiState st)           { if (added_ && hwnd_) Sync(2, st); }
    void OnTaskbarCreated(UiState st) { if (added_) { added_ = false; Add(st); } }
    void Remove();
    void ShowContextMenu(bool enabled, bool quickLockActive = false);
private:
    void Sync(int op, UiState st);
    HWND hwnd_ = nullptr; HICON fallback_ = nullptr, icons_[4] = {};
    bool added_ = false, english_ = false;
};
