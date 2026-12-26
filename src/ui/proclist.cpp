/* CursorLock - ui/proclist.cpp | 零 OpenProcess：Toolhelp32 + PID 复用防护 + DWM 可见外框 + WM_GETICON */
#include "proclist.h"
#include "../core/text.h"
#include "../core/ui_state.h"
#include <tlhelp32.h>
#include <algorithm>
#include <math.h>
#include <string.h>

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

namespace {
using PFN_DwmGetAttr = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);

HMODULE        g_dwmMod     = nullptr;
PFN_DwmGetAttr g_dwmGetAttr = nullptr;
bool           g_dwmTried   = false;

PFN_DwmGetAttr DwmGetAttrFn() {
    if (!g_dwmTried) {
        g_dwmTried = true;
        g_dwmMod = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (g_dwmMod) {
            if (FARPROC r = GetProcAddress(g_dwmMod, "DwmGetWindowAttribute"))
                memcpy(&g_dwmGetAttr, &r, sizeof(g_dwmGetAttr));
        }
    }
    return g_dwmGetAttr;
}

inline float Cov(float d, float r) { float t = r + 0.5f - d; return t <= 0 ? 0.0f : (t >= 1 ? 1.0f : t); }

HBITMAP MakeDib(HDC scr, int cx, int cy, void** bits) {
    BITMAPV5HEADER bi = {}; bi.bV5Size = sizeof(bi); bi.bV5Width = cx; bi.bV5Height = -cy;
    bi.bV5Planes = 1; bi.bV5BitCount = 32; bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    return CreateDIBSection(scr, (BITMAPINFO*)&bi, DIB_RGB_COLORS, bits, nullptr, 0);
}

ProcIconPixels RasterizeIcon(HICON hIcon, int cx, int cy) {
    ProcIconPixels out;
    HDC scr = (hIcon && cx > 0 && cy > 0) ? GetDC(nullptr) : nullptr; if (!scr) return out;
    void* bits = nullptr; HBITMAP dib = MakeDib(scr, cx, cy, &bits);
    HDC mem = dib && bits ? CreateCompatibleDC(scr) : nullptr;
    if (!mem) { if (dib) DeleteObject(dib); ReleaseDC(nullptr, scr); return out; }

    const size_t n = (size_t)cx * (size_t)cy;
    memset(bits, 0, n * 4);
    HGDIOBJ old = SelectObject(mem, dib); DrawIconEx(mem, 0, 0, hIcon, cx, cy, 0, nullptr, DI_NORMAL); SelectObject(mem, old);
    const uint32_t* src = (const uint32_t*)bits;
    bool hasA = false; for (size_t i = 0; i < n; ++i) if (src[i] & 0xFF000000u) { hasA = true; break; }

    out.width = cx; out.height = cy; out.bgra.resize(n, 0);
    if (hasA) {
        for (size_t i = 0; i < n; ++i) {
            uint32_t p = src[i], a = (p >> 24) & 255u, r = (p >> 16) & 255u, g = (p >> 8) & 255u, b = p & 255u;
            if (r > a) r = a; if (g > a) g = a; if (b > a) b = a;
            out.bgra[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    } else {
        void* mb = nullptr; HBITMAP md = MakeDib(scr, cx, cy, &mb);
        if (md && mb) {
            memset(mb, 0xFF, n * 4);
            HGDIOBJ om = SelectObject(mem, md); DrawIconEx(mem, 0, 0, hIcon, cx, cy, 0, nullptr, DI_MASK); SelectObject(mem, om);
            const uint32_t* ms = (const uint32_t*)mb;
            for (size_t i = 0; i < n; ++i) out.bgra[i] = !(ms[i] & 0xFFFFFFu) ? (0xFF000000u | (src[i] & 0xFFFFFFu)) : 0u;
        } else for (size_t i = 0; i < n; ++i) out.bgra[i] = (src[i] & 0xFFFFFFu) ? (0xFF000000u | (src[i] & 0xFFFFFFu)) : 0u;
        if (md) DeleteObject(md);
    }
    DeleteDC(mem); DeleteObject(dib); ReleaseDC(nullptr, scr); return out;
}

HICON GetWindowIconOnly(HWND h) {
    DWORD_PTR r = 0;
    for (WPARAM tp : { (WPARAM)ICON_SMALL2, (WPARAM)ICON_SMALL, (WPARAM)ICON_BIG })
        if (SendMessageTimeoutW(h, WM_GETICON, tp, 0, SMTO_ABORTIFHUNG, 20, &r) && r) return (HICON)r;
    HICON ic = (HICON)GetClassLongPtrW(h, GCLP_HICONSM);
    return ic ? ic : (HICON)GetClassLongPtrW(h, GCLP_HICON);
}

struct ScanCtx {
    std::vector<ProcEntry>* out;
    std::vector<int>* scores;
    std::unordered_map<DWORD, std::wstring>* pidMap;
    ProcIconPixels fb;
    DWORD selfPid;
    int cx, cy;
};

BOOL CALLBACK EnumProc(HWND h, LPARAM lp) {
    auto* ctx = reinterpret_cast<ScanCtx*>(lp);
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) || GetWindowTextLengthW(h) <= 0) return TRUE;
    if (auto fn = DwmGetAttrFn()) { DWORD clk = 0; if (SUCCEEDED(fn(h, 14, &clk, sizeof(clk))) && clk) return TRUE; }
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (!pid || pid == ctx->selfPid) return TRUE;
    auto it = ctx->pidMap->find(pid);
    if (it == ctx->pidMap->end() || it->second.empty()) return TRUE;

    int existing = -1;
    for (size_t i = 0; i < ctx->out->size(); ++i)
        if (_wcsicmp((*ctx->out)[i].name.c_str(), it->second.c_str()) == 0) { existing = (int)i; break; }

    RECT wr = {};
    const bool hasRect = GetWindowRect(h, &wr) != FALSE;
    const bool isLarge = hasRect && !IsIconic(h) && (wr.right - wr.left) >= 160 && (wr.bottom - wr.top) >= 120;
    if (existing >= 0) {
        const int curScore = (*ctx->scores)[(size_t)existing];
        if (curScore >= 3 || (!isLarge && curScore >= 2)) return TRUE;
    }

    HICON ic = GetWindowIconOnly(h);
    const int score = (isLarge ? 2 : 0) + (ic ? 1 : 0);
    if (existing >= 0 && score <= (*ctx->scores)[(size_t)existing]) return TRUE;

    wchar_t title[256] = {}; GetWindowTextW(h, title, 256);
    ProcEntry e{ it->second, title, ic ? RasterizeIcon(ic, ctx->cx, ctx->cy) : ctx->fb, true };
    if (e.icon.bgra.empty()) e.icon = ctx->fb;
    if (existing >= 0) {
        (*ctx->out)[(size_t)existing] = std::move(e);
        (*ctx->scores)[(size_t)existing] = score;
    } else {
        ctx->out->push_back(std::move(e));
        ctx->scores->push_back(score);
    }
    return TRUE;
}
} // namespace

void BuildPidNameMap(PidNameCache& cache, DWORD nowTick) {
    cache.pidToName.clear(); if (cache.hwndToPid.size() > 128) cache.hwndToPid.clear();
    cache.lastRefreshTick = nowTick; ++cache.refreshSeq;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = {}; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) do { cache.pidToName[pe.th32ProcessID] = FileNameNoExt(pe.szExeFile); } while (Process32NextW(snap, &pe));
    CloseHandle(snap);
}

std::wstring LookupForegroundProcessName(HWND fg, DWORD pid, DWORD nowTick, PidNameCache& cache) {
    if (!pid) return L"";
    const auto hit = fg ? cache.hwndToPid.find(fg) : cache.hwndToPid.end();
    const bool seen = hit != cache.hwndToPid.end();
    const uint32_t el = cache.lastRefreshTick ? (uint32_t)(nowTick - cache.lastRefreshTick) : 0xFFFFFFFFu;
    if (ShouldRefreshPidCache(cache.pidToName.count(pid) != 0, seen, seen && hit->second != pid, el)) BuildPidNameMap(cache, nowTick);
    if (fg) cache.hwndToPid[fg] = pid;
    auto it = cache.pidToName.find(pid); return it != cache.pidToName.end() ? it->second : L"";
}

bool QueryVisibleWindowBounds(HWND hwnd, RECT& outRect) {
    if (!hwnd) return false;
    if (auto fn = DwmGetAttrFn(); fn && SUCCEEDED(fn(hwnd, 9, &outRect, sizeof(outRect))) && outRect.right > outRect.left && outRect.bottom > outRect.top) return true;
    return GetWindowRect(hwnd, &outRect) && outRect.right > outRect.left && outRect.bottom > outRect.top;
}

bool IsWindowCloaked(HWND hwnd) {
    if (!hwnd) return false;
    if (auto fn = DwmGetAttrFn()) {
        DWORD cloaked = 0;
        if (SUCCEEDED(fn(hwnd, 14, &cloaked, sizeof(cloaked))) && cloaked != 0) return true;
    }
    return false;
}

bool IsDesktopOrShellWindow(HWND hwnd) {
    if (!hwnd || hwnd == GetDesktopWindow() || hwnd == GetShellWindow()) return true;
    wchar_t cls[64] = {};
    if (GetClassNameW(hwnd, cls, 64) <= 0) return false;
    static const wchar_t* const kShellClasses[] = {
        L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd",
        L"NotifyIconOverflowWindow", L"TaskListThumbnailWnd"
    };
    for (const wchar_t* s : kShellClasses)
        if (_wcsicmp(cls, s) == 0) return true;
    return false;
}

void UnloadDwmApi() {
    if (g_dwmMod) { FreeLibrary(g_dwmMod); g_dwmMod = nullptr; }
    g_dwmGetAttr = nullptr;
    g_dwmTried = false;
}

ProcIconPixels MakePlaceholderIconPixels(int cx, int cy, bool runFb) {
    ProcIconPixels out; if (cx <= 0 || cy <= 0) return out;
    out.width = cx; out.height = cy; out.bgra.assign((size_t)cx * (size_t)cy, 0);
    const float c = (cx - 1) * 0.5f, rO = cx * 0.39f, rw = runFb ? rO : cx * 0.13f;
    const uint32_t cr = runFb ? 120u : 158u, cg = runFb ? 148u : 158u, cb = runFb ? 186u : 166u;
    for (int y = 0; y < cy; ++y) for (int x = 0; x < cx; ++x) {
        const float dx = x - c, dy = y - c, d = sqrtf(dx * dx + dy * dy);
        float a = runFb ? Cov(d, rO) : (Cov(d, rO) - Cov(d, rO - rw)); if (a < 0) a = 0;
        const uint32_t al = (uint32_t)(a * 255.0f + 0.5f);
        out.bgra[(size_t)y * (size_t)cx + (size_t)x] = (al << 24) | (((cr * al + 127u) / 255u) << 16) | (((cg * al + 127u) / 255u) << 8) | ((cb * al + 127u) / 255u);
    }
    return out;
}

void ScanProcesses(int iconCx, int iconCy, std::vector<ProcEntry>& out, PidNameCache& pidCache) {
    out.clear(); BuildPidNameMap(pidCache, GetTickCount());
    std::vector<int> scores;
    ScanCtx ctx{ &out, &scores, &pidCache.pidToName, MakePlaceholderIconPixels(iconCx, iconCy, true), GetCurrentProcessId(), iconCx, iconCy };
    EnumWindows(EnumProc, (LPARAM)&ctx);
    std::sort(out.begin(), out.end(), [](const ProcEntry& a, const ProcEntry& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
}
