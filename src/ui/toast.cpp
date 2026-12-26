/* CursorLock - ui/toast.cpp | 零 GDI+ 软光栅 Apple 胶囊提示 (UpdateLayeredWindow) + 动态 winmm 合成柔音 */
#include "toast.h"
#include "theme.h"
#include <math.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {
constexpr const wchar_t* kToastClass   = L"CursorLockToastWndClass";
constexpr UINT_PTR       IDT_TOAST_ANIM = 1;
constexpr DWORD          kSndAsync      = 0x0001u;
constexpr DWORD          kSndNoDefault  = 0x0002u;
constexpr DWORD          kSndMemory     = 0x0004u;
constexpr float          kPi            = 3.14159265358979323846f;
constexpr float          kFadeInMs      = 130.0f;
constexpr float          kHoldEndMs     = 640.0f;
constexpr float          kTotalMs       = 900.0f;

inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float EaseOutCubic(float t) { const float u = 1.0f - Clamp01(t); return 1.0f - u * u * u; }
inline float EaseInCubic(float t)  { const float u = Clamp01(t); return u * u * u; }

void TrimIfHostHidden(HWND hostHwnd) {
    if (hostHwnd && !IsWindowVisible(hostHwnd)) {
        HeapCompact(GetProcessHeap(), 0);
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    }
}

int QueryDpiFor(HWND hwnd, int fallbackDpi) {
    typedef UINT(WINAPI* PFN_GetDpiForWindow)(HWND);
    static PFN_GetDpiForWindow fn = []() {
        PFN_GetDpiForWindow p = nullptr;
        if (HMODULE m = GetModuleHandleW(L"user32.dll"))
            if (FARPROC r = GetProcAddress(m, "GetDpiForWindow")) memcpy(&p, &r, sizeof(p));
        return p;
    }();
    if (fn && hwnd) {
        const UINT d = fn(hwnd);
        if (d >= 72u && d <= 480u) return (int)d;
    }
    return fallbackDpi > 0 ? fallbackDpi : 96;
}

bool HasFontFace(HDC dc, const wchar_t* face) {
    HFONT f = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    if (!f) return false;
    HGDIOBJ old = SelectObject(dc, f);
    wchar_t got[64] = {};
    GetTextFaceW(dc, 64, got);
    SelectObject(dc, old);
    DeleteObject(f);
    return _wcsicmp(got, face) == 0;
}

/* 水平胶囊有向距离场：<0 在胶囊内，=0 为外边界，>0 在胶囊外 */
inline float CapsuleSdf(float x, float y, float cx0, float cx1, float cy, float rad) {
    const float qx = x < cx0 ? cx0 : (x > cx1 ? cx1 : x);
    const float dx = x - qx, dy = y - cy;
    return sqrtf(dx * dx + dy * dy) - rad;
}

struct PremulPixel {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
    void BlendOver(float sr, float sg, float sb, float sa) {
        if (sa <= 0.0001f) return;
        const float inv = 1.0f - sa;
        r = sr * sa + r * inv;
        g = sg * sa + g * inv;
        b = sb * sa + b * inv;
        a = sa + a * inv;
    }
    uint32_t PackBgra() const {
        int ai = (int)(Clamp01(a) * 255.0f + 0.5f);
        int ri = (int)(Clamp01(r) * 255.0f + 0.5f);
        int gi = (int)(Clamp01(g) * 255.0f + 0.5f);
        int bi = (int)(Clamp01(b) * 255.0f + 0.5f);
        if (ri > ai) ri = ai;
        if (gi > ai) gi = ai;
        if (bi > ai) bi = ai;
        return ((uint32_t)ai << 24) | ((uint32_t)ri << 16) | ((uint32_t)gi << 8) | (uint32_t)bi;
    }
};

void UnpackRgb(uint32_t argb, float& r, float& g, float& b) {
    r = (float)((argb >> 16) & 255u) / 255.0f;
    g = (float)((argb >> 8) & 255u) / 255.0f;
    b = (float)(argb & 255u) / 255.0f;
}

void WriteLe16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back((uint8_t)(v & 0xFFu));
    buf.push_back((uint8_t)((v >> 8) & 0xFFu));
}

void WriteLe32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back((uint8_t)(v & 0xFFu));
    buf.push_back((uint8_t)((v >> 8) & 0xFFu));
    buf.push_back((uint8_t)((v >> 16) & 0xFFu));
    buf.push_back((uint8_t)((v >> 24) & 0xFFu));
}
} // namespace

StatusFeedback::~StatusFeedback() { Shutdown(); }

void StatusFeedback::Init(HINSTANCE hInst, HWND hostHwnd, UINT_PTR audioUnloadTimerId) {
    hInst_ = hInst;
    hostHwnd_ = hostHwnd;
    audioUnloadTimerId_ = audioUnloadTimerId;
    QueryPerformanceFrequency(&qpcFreq_);
}

void StatusFeedback::Shutdown() {
    HideToastNow();
    if (toastHwnd_) {
        DestroyWindow(toastHwnd_);
        toastHwnd_ = nullptr;
    }
    if (classReg_ && hInst_) {
        UnregisterClassW(kToastClass, hInst_);
        classReg_ = false;
    }
    UnloadAudio();
    hostHwnd_ = nullptr;
}

void StatusFeedback::ReleaseDormantResources() {
    if (!toastActive_) {
        ReleaseToastSurface();
        if (toastHwnd_) {
            DestroyWindow(toastHwnd_);
            toastHwnd_ = nullptr;
        }
    }
    if (!audioPlaying_) UnloadAudio();
}

StatusFeedback::Tone StatusFeedback::ToneFor(FeedbackEvent ev) {
    switch (ev) {
    case FeedbackEvent::Locked:
    case FeedbackEvent::QuickLocked:
    case FeedbackEvent::QuickLockedMonitor:
    case FeedbackEvent::Enabled:
        return Tone::Ok;
    case FeedbackEvent::Unlocked:
    case FeedbackEvent::QuickUnlocked:
        return Tone::Warn;
    case FeedbackEvent::Disabled:
        return Tone::Off;
    default:
        return Tone::Neutral;
    }
}

void StatusFeedback::Notify(FeedbackEvent ev, const std::wstring& message, bool showToast, bool playSound,
                            bool darkMode, HWND anchorHwnd, int fallbackDpi, bool english, HMONITOR anchorMon) {
    if (ev == FeedbackEvent::None) return;

    if (playSound) PlayChime(ev);

    if (!showToast || message.empty()) return;
    ShowToastInternal(message, ToneFor(ev), darkMode, anchorHwnd, fallbackDpi, english, anchorMon);
}

void StatusFeedback::ShowNotice(const std::wstring& message, bool isError, bool darkMode,
                                HWND anchorHwnd, int fallbackDpi, bool english) {
    if (message.empty()) return;
    ShowToastInternal(message, isError ? Tone::Off : Tone::Warn, darkMode, anchorHwnd, fallbackDpi, english, nullptr);
}

void StatusFeedback::ShowToastInternal(const std::wstring& message, Tone tone, bool darkMode,
                                       HWND anchorHwnd, int fallbackDpi, bool english, HMONITOR anchorMon) {
    HMONITOR hm = anchorMon ? anchorMon : (anchorHwnd ? MonitorFromWindow(anchorHwnd, MONITOR_DEFAULTTONEAREST) : nullptr);
    if (!hm) {
        POINT cp = {};
        GetCursorPos(&cp);
        hm = MonitorFromPoint(cp, MONITOR_DEFAULTTONEAREST);
    }
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (!hm || !GetMonitorInfoW(hm, &mi)) {
        mi.rcMonitor = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    }

    const int dpi = QueryDpiFor(anchorHwnd ? anchorHwnd : hostHwnd_, fallbackDpi);
    toastDpi_ = dpi;
    int w = 0, h = 0;
    if (!EnsureToastWindow() || !RenderToastSurface(message, tone, darkMode, dpi, english, w, h)) return;

    const float sc = (float)dpi / 96.0f;
    const int padTop = (int)floorf(8.0f * sc + 0.5f);
    const int topInset = (int)floorf(36.0f * sc + 0.5f);
    baseX_ = (mi.rcMonitor.left + mi.rcMonitor.right - w) / 2;
    baseY_ = mi.rcMonitor.top + topInset - padTop;

    QueryPerformanceCounter(&animStartQpc_);
    toastActive_ = true;
    UpdateToastFrame();
    SetWindowPos(toastHwnd_, HWND_TOPMOST, baseX_, baseY_, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOSENDCHANGING);
    SetTimer(toastHwnd_, IDT_TOAST_ANIM, 16, nullptr);
}

void StatusFeedback::HideToastNow() {
    if (toastHwnd_) {
        KillTimer(toastHwnd_, IDT_TOAST_ANIM);
        ShowWindow(toastHwnd_, SW_HIDE);
    }
    toastActive_ = false;
    ReleaseToastSurface();
}

bool StatusFeedback::EnsureToastWindow() {
    if (toastHwnd_ && IsWindow(toastHwnd_)) return true;
    if (!hInst_) return false;
    if (!classReg_) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ToastWndProc;
        wc.hInstance = hInst_;
        wc.lpszClassName = kToastClass;
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        classReg_ = true;
    }
    const DWORD ex = WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED;
    toastHwnd_ = CreateWindowExW(ex, kToastClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hInst_, this);
    return toastHwnd_ != nullptr;
}

void StatusFeedback::ReleaseToastSurface() {
    if (dibDc_ && dibOld_) { SelectObject(dibDc_, dibOld_); dibOld_ = nullptr; }
    if (dibBmp_) { DeleteObject(dibBmp_); dibBmp_ = nullptr; }
    if (dibDc_)  { DeleteDC(dibDc_); dibDc_ = nullptr; }
    dibW_ = dibH_ = 0;
}

bool StatusFeedback::RenderToastSurface(const std::wstring& text, Tone tone, bool darkMode, int dpi, bool english,
                                        int& outW, int& outH) {
    ReleaseToastSurface();
    HDC scr = GetDC(nullptr);
    if (!scr) return false;

    const float sc = (float)dpi / 96.0f;
    HDC txtDc = CreateCompatibleDC(scr);
    if (!txtDc) { ReleaseDC(nullptr, scr); return false; }

    const wchar_t* face = L"Microsoft YaHei UI";
    int weight = FW_BOLD;
    if (english) {
        if (HasFontFace(txtDc, L"Segoe UI Variable Text Semibold")) { face = L"Segoe UI Variable Text Semibold"; weight = FW_NORMAL; }
        else if (HasFontFace(txtDc, L"Segoe UI Semibold"))          { face = L"Segoe UI Semibold"; weight = FW_NORMAL; }
        else if (HasFontFace(txtDc, L"Segoe UI Variable Text"))     { face = L"Segoe UI Variable Text"; weight = FW_SEMIBOLD; }
        else                                                        { face = L"Segoe UI"; weight = FW_SEMIBOLD; }
    }
    const int fontPx = (int)floorf(12.5f * sc + 0.5f);
    HFONT hFont = CreateFontW(-fontPx, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, face);
    if (!hFont) { DeleteDC(txtDc); ReleaseDC(nullptr, scr); return false; }

    HGDIOBJ oldF = SelectObject(txtDc, hFont);
    SIZE tsz = {};
    GetTextExtentPoint32W(txtDc, text.c_str(), (int)text.size(), &tsz);
    const int maxTextW = (int)floorf(340.0f * sc + 0.5f);
    const bool clipped = tsz.cx > maxTextW;
    const int textW = clipped ? maxTextW : (tsz.cx < 1 ? 1 : tsz.cx);
    const int textH = tsz.cy > 0 ? tsz.cy : fontPx + 4;

    /* 在黑底临时 DIB 上绘制灰度抗锯齿文本并实测真实墨水上下边界（确保绝对光学垂直居中） */
    const int scratchW = textW + 8;
    const int scratchH = textH + 12;
    BITMAPINFO tbi = {};
    tbi.bmiHeader = { sizeof(BITMAPINFOHEADER), scratchW, -scratchH, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* txtBits = nullptr;
    HBITMAP txtBmp = CreateDIBSection(scr, &tbi, DIB_RGB_COLORS, &txtBits, nullptr, 0);
    if (!txtBmp || !txtBits) {
        SelectObject(txtDc, oldF); DeleteObject(hFont);
        if (txtBmp) DeleteObject(txtBmp);
        DeleteDC(txtDc); ReleaseDC(nullptr, scr);
        return false;
    }

    HGDIOBJ oldTxtBmp = SelectObject(txtDc, txtBmp);
    memset(txtBits, 0, (size_t)scratchW * (size_t)scratchH * 4u);
    SetBkMode(txtDc, TRANSPARENT);
    SetTextColor(txtDc, RGB(255, 255, 255));
    RECT trc = { 2, 4, 2 + textW + (clipped ? 0 : 4), 4 + textH + 4 };
    const UINT dtFlags = DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | (clipped ? DT_END_ELLIPSIS : 0u);
    DrawTextW(txtDc, text.c_str(), (int)text.size(), &trc, dtFlags);
    GdiFlush();

    const uint32_t* tp = reinterpret_cast<const uint32_t*>(txtBits);
    int inkMinY = scratchH, inkMaxY = -1;
    for (int y = 0; y < scratchH; ++y) {
        for (int x = 0; x < scratchW; ++x) {
            if ((tp[(size_t)y * (size_t)scratchW + (size_t)x] & 0xFFu) > 24u) {
                if (y < inkMinY) inkMinY = y;
                if (y > inkMaxY) inkMaxY = y;
            }
        }
    }
    const float inkMidY = (inkMaxY >= inkMinY) ? ((float)(inkMinY + inkMaxY) * 0.5f) : (4.0f + (float)textH * 0.5f);

    /* 胶囊几何尺寸（物理像素） */
    const int padX    = (int)floorf(14.0f * sc + 0.5f);
    const int padTop  = (int)floorf(8.0f * sc + 0.5f);
    const int padBot  = (int)floorf(18.0f * sc + 0.5f);
    const int pillH   = (int)floorf(34.0f * sc + 0.5f);
    const int dotLeft = (int)floorf(14.0f * sc + 0.5f);
    const int dotD    = (int)floorf(8.0f * sc + 0.5f);
    const int dotGap  = (int)floorf(8.5f * sc + 0.5f);
    const int rightIn = (int)floorf(16.0f * sc + 0.5f);
    const int minW    = (int)floorf(112.0f * sc + 0.5f);
    int pillW = dotLeft + dotD + dotGap + textW + rightIn;
    if (pillW < minW) pillW = minW;

    const int w = pillW + padX * 2;
    const int h = pillH + padTop + padBot;

    BITMAPINFO bi = {};
    bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    dibDc_ = CreateCompatibleDC(scr);
    if (dibDc_) dibBmp_ = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dibDc_ || !dibBmp_ || !bits) {
        SelectObject(txtDc, oldTxtBmp); SelectObject(txtDc, oldF);
        DeleteObject(txtBmp); DeleteObject(hFont); DeleteDC(txtDc); ReleaseDC(nullptr, scr);
        ReleaseToastSurface();
        return false;
    }
    dibOld_ = SelectObject(dibDc_, dibBmp_);
    dibW_ = w; dibH_ = h;

    /* 调色板（对齐 theme.h / DESIGN.md） */
    const theme::Palette& pal = theme::GetPalette(darkMode);
    const float rad   = (float)pillH * 0.5f;
    const float px0   = (float)padX;
    const float py0   = (float)padTop;
    const float px1   = px0 + (float)pillW;
    const float py1   = py0 + (float)pillH;
    const float cx0   = px0 + rad;
    const float cx1   = px1 - rad;
    const float cy    = (py0 + py1) * 0.5f;
    const float dotCx = px0 + (float)dotLeft + (float)dotD * 0.5f;
    const float dotR  = (float)dotD * 0.5f;

    float dotRCol = 0, dotGCol = 0, dotBCol = 0;
    UnpackRgb(pal.stDot[(int)tone], dotRCol, dotGCol, dotBCol);

    float txtR = 0, txtG = 0, txtB = 0;
    UnpackRgb(pal.txt1, txtR, txtG, txtB);

    const float topBgR = darkMode ? (30.0f / 255.0f) : 1.0f;
    const float topBgG = darkMode ? (30.0f / 255.0f) : 1.0f;
    const float topBgB = darkMode ? (36.0f / 255.0f) : 1.0f;
    const float botBgR = darkMode ? (20.0f / 255.0f) : (247.0f / 255.0f);
    const float botBgG = darkMode ? (20.0f / 255.0f) : (247.0f / 255.0f);
    const float botBgB = darkMode ? (25.0f / 255.0f) : (250.0f / 255.0f);
    const float pillAlpha = darkMode ? 0.92f : 0.96f;

    const float shOffY   = 4.0f * sc;
    const float shBlur   = 7.5f * sc;
    const float shMaxA   = darkMode ? 0.44f : 0.16f;
    const float bw       = sc > 1.25f ? 0.85f * sc : 1.0f;
    const float glowSig2 = 2.0f * (dotR * 1.5f) * (dotR * 1.5f);

    const int contentW = dotLeft + dotD + dotGap + textW + rightIn;
    const int extraX   = (pillW - contentW) / 2;
    const int textDstX = (int)px0 + extraX + dotLeft + dotD + dotGap - 2;
    const int textDstY = (int)floorf(cy - inkMidY + 0.5f);
    const float adjDotCx = dotCx + (float)extraX;

    uint32_t* dst = reinterpret_cast<uint32_t*>(bits);
    for (int y = 0; y < h; ++y) {
        const float fy = (float)y + 0.5f;
        const float gradT = Clamp01((fy - py0) / (float)pillH);
        const float bgR = topBgR + (botBgR - topBgR) * gradT;
        const float bgG = topBgG + (botBgG - topBgG) * gradT;
        const float bgB = topBgB + (botBgB - topBgB) * gradT;
        const float bdTopBoost = darkMode ? (1.0f - gradT) * 0.08f : 0.0f;

        for (int x = 0; x < w; ++x) {
            const float fx = (float)x + 0.5f;
            PremulPixel px;

            /* 1) 柔和投影 */
            const float sdist = CapsuleSdf(fx, fy - shOffY, cx0, cx1, cy, rad);
            if (sdist < shBlur * 2.4f) {
                const float sd = sdist > 0.0f ? sdist : 0.0f;
                const float sa = expf(-(sd * sd) / (shBlur * shBlur)) * shMaxA;
                px.BlendOver(0.0f, 0.0f, 0.0f, sa);
            }

            /* 2) 胶囊主体 + 1px 玻璃细边 */
            const float dist = CapsuleSdf(fx, fy, cx0, cx1, cy, rad);
            const float inside = Clamp01(0.5f - dist);
            if (inside > 0.0f) {
                px.BlendOver(bgR, bgG, bgB, pillAlpha * inside);

                const float bdDist = fabsf(dist + bw * 0.5f);
                const float bdCov = Clamp01(bw * 0.65f - bdDist) * inside;
                if (bdCov > 0.0f) {
                    if (darkMode) px.BlendOver(1.0f, 1.0f, 1.0f, (0.13f + bdTopBoost) * bdCov);
                    else          px.BlendOver(0.0f, 0.0f, 0.0f, 0.09f * bdCov);
                }

                /* 3) 状态圆点 + 暗色柔光晕 */
                const float ddx = fx - adjDotCx, ddy = fy - cy;
                const float dd2 = ddx * ddx + ddy * ddy;
                if (darkMode && dd2 < (dotR * 4.5f) * (dotR * 4.5f)) {
                    const float ga = expf(-dd2 / glowSig2) * 0.28f * inside;
                    px.BlendOver(dotRCol, dotGCol, dotBCol, ga);
                }
                if (dd2 < (dotR + 1.5f) * (dotR + 1.5f)) {
                    const float dcov = Clamp01(dotR + 0.5f - sqrtf(dd2)) * inside;
                    px.BlendOver(dotRCol, dotGCol, dotBCol, dcov);
                }

                /* 4) 灰度抗锯齿文字合成 */
                const int tx = x - textDstX, ty = y - textDstY;
                if (tx >= 0 && tx < scratchW && ty >= 0 && ty < scratchH) {
                    const uint32_t cov8 = tp[(size_t)ty * (size_t)scratchW + (size_t)tx] & 0xFFu;
                    if (cov8 > 0u) {
                        float ta = (float)cov8 / 255.0f;
                        if (darkMode) ta = powf(ta, 0.88f);
                        px.BlendOver(txtR, txtG, txtB, ta * inside);
                    }
                }
            }

            dst[(size_t)y * (size_t)w + (size_t)x] = px.PackBgra();
        }
    }

    SelectObject(txtDc, oldTxtBmp);
    SelectObject(txtDc, oldF);
    DeleteObject(txtBmp);
    DeleteObject(hFont);
    DeleteDC(txtDc);
    ReleaseDC(nullptr, scr);

    outW = w; outH = h;
    return true;
}

void StatusFeedback::UpdateToastFrame() {
    if (!toastActive_ || !toastHwnd_ || !dibDc_ || dibW_ <= 0 || dibH_ <= 0) return;

    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    const float elapsedMs = qpcFreq_.QuadPart > 0
        ? (float)((double)(now.QuadPart - animStartQpc_.QuadPart) * 1000.0 / (double)qpcFreq_.QuadPart)
        : kTotalMs;

    if (elapsedMs >= kTotalMs) {
        HideToastNow();
        TrimIfHostHidden(hostHwnd_);
        return;
    }

    const float sc = (float)toastDpi_ / 96.0f;
    float alpha = 1.0f;
    float dyDip = 0.0f;
    if (elapsedMs < kFadeInMs) {
        const float p = EaseOutCubic(elapsedMs / kFadeInMs);
        alpha = p;
        dyDip = (1.0f - p) * -6.0f;
    } else if (elapsedMs > kHoldEndMs) {
        const float p = EaseInCubic((elapsedMs - kHoldEndMs) / (kTotalMs - kHoldEndMs));
        alpha = 1.0f - p;
        dyDip = -p * 4.0f;
    }

    POINT ptDst = { baseX_, baseY_ + (int)floorf(dyDip * sc + 0.5f) };
    POINT ptSrc = { 0, 0 };
    SIZE  sz    = { dibW_, dibH_ };
    BLENDFUNCTION bf = {};
    bf.BlendOp = AC_SRC_OVER;
    bf.BlendFlags = 0;
    bf.SourceConstantAlpha = (BYTE)(Clamp01(alpha) * 255.0f + 0.5f);
    bf.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(toastHwnd_, nullptr, &ptDst, &sz, dibDc_, &ptSrc, 0, &bf, ULW_ALPHA);
}

LRESULT CALLBACK StatusFeedback::ToastWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StatusFeedback* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<StatusFeedback*>(reinterpret_cast<const CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<StatusFeedback*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    switch (msg) {
    case WM_NCHITTEST:     return HTTRANSPARENT;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND:    return 1;
    case WM_TIMER:
        if (wp == IDT_TOAST_ANIM && self) self->UpdateToastFrame();
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

std::vector<uint8_t> StatusFeedback::BuildChimeWav(int kind) {
    constexpr uint32_t kRate = 24000u;
    const float durSec = (kind == 2) ? 0.095f : 0.130f;
    const uint32_t nSamples = (uint32_t)(durSec * (float)kRate);
    const uint32_t dataBytes = nSamples * 2u;

    std::vector<uint8_t> wav;
    wav.reserve(44u + dataBytes);
    const char riff[4] = { 'R', 'I', 'F', 'F' };
    const char wave[4] = { 'W', 'A', 'V', 'E' };
    const char fmt[4]  = { 'f', 'm', 't', ' ' };
    const char data[4] = { 'd', 'a', 't', 'a' };
    wav.insert(wav.end(), riff, riff + 4); WriteLe32(wav, 36u + dataBytes);
    wav.insert(wav.end(), wave, wave + 4);
    wav.insert(wav.end(), fmt,  fmt  + 4); WriteLe32(wav, 16u);
    WriteLe16(wav, 1u);          /* PCM */
    WriteLe16(wav, 1u);          /* Mono */
    WriteLe32(wav, kRate);
    WriteLe32(wav, kRate * 2u);  /* ByteRate */
    WriteLe16(wav, 2u);          /* BlockAlign */
    WriteLe16(wav, 16u);         /* BitsPerSample */
    wav.insert(wav.end(), data, data + 4); WriteLe32(wav, dataBytes);

    auto noteSample = [](float t, float start, float freq, float h2, float tau, float amp) -> float {
        const float dt = t - start;
        if (dt < 0.0f) return 0.0f;
        const float atk = dt < 0.005f ? 0.5f * (1.0f - cosf(kPi * dt / 0.005f)) : 1.0f;
        const float env = atk * expf(-dt / tau);
        return amp * env * (sinf(2.0f * kPi * freq * dt) + h2 * sinf(4.0f * kPi * freq * dt));
    };

    for (uint32_t i = 0; i < nSamples; ++i) {
        const float t = (float)i / (float)kRate;
        float s = 0.0f;
        if (kind == 0) {
            /* 锁定 / 启用：柔和上行双音 E5 -> A5 */
            s += noteSample(t, 0.000f, 659.25f, 0.16f, 0.036f, 0.16f);
            s += noteSample(t, 0.042f, 880.00f, 0.14f, 0.042f, 0.18f);
        } else if (kind == 1) {
            /* 解锁：柔和下行双音 G5 -> D5 */
            s += noteSample(t, 0.000f, 783.99f, 0.14f, 0.034f, 0.16f);
            s += noteSample(t, 0.042f, 587.33f, 0.12f, 0.044f, 0.17f);
        } else {
            /* 停用：单声低柔提示 A4 */
            s += noteSample(t, 0.000f, 440.00f, 0.10f, 0.032f, 0.16f);
        }
        /* 尾部 8ms 余弦归零防爆音 */
        const float rem = durSec - t;
        if (rem < 0.008f) s *= 0.5f * (1.0f - cosf(kPi * (rem > 0.0f ? rem : 0.0f) / 0.008f));
        if (s > 0.95f) s = 0.95f; else if (s < -0.95f) s = -0.95f;
        const int16_t pcm = (int16_t)(s * 32767.0f);
        WriteLe16(wav, (uint16_t)pcm);
    }
    return wav;
}

void StatusFeedback::PlayChime(FeedbackEvent ev) {
    int kind = 0;
    switch (ev) {
    case FeedbackEvent::Locked:
    case FeedbackEvent::QuickLocked:
    case FeedbackEvent::QuickLockedMonitor:
    case FeedbackEvent::Enabled:
        kind = 0; break;
    case FeedbackEvent::Unlocked:
    case FeedbackEvent::QuickUnlocked:
        kind = 1; break;
    case FeedbackEvent::Disabled:
        kind = 2; break;
    default:
        return;
    }

    if (!hWinmm_) hWinmm_ = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!hWinmm_) return;

    using PFN_PlaySoundW = BOOL(WINAPI*)(LPCWSTR, HMODULE, DWORD);
    PFN_PlaySoundW fn = nullptr;
    if (FARPROC r = GetProcAddress(hWinmm_, "PlaySoundW")) memcpy(&fn, &r, sizeof(fn));
    if (!fn) return;

    fn(nullptr, nullptr, 0);
    wavBuf_ = BuildChimeWav(kind);
    if (fn(reinterpret_cast<LPCWSTR>(wavBuf_.data()), nullptr, kSndMemory | kSndAsync | kSndNoDefault)) {
        audioPlaying_ = true;
        if (hostHwnd_ && audioUnloadTimerId_) SetTimer(hostHwnd_, audioUnloadTimerId_, 1800, nullptr);
    } else {
        UnloadAudio();
    }
}

void StatusFeedback::StopAudio() {
    if (hWinmm_) {
        using PFN_PlaySoundW = BOOL(WINAPI*)(LPCWSTR, HMODULE, DWORD);
        PFN_PlaySoundW fn = nullptr;
        if (FARPROC r = GetProcAddress(hWinmm_, "PlaySoundW")) memcpy(&fn, &r, sizeof(fn));
        if (fn) fn(nullptr, nullptr, 0);
        if (hostHwnd_ && audioUnloadTimerId_) {
            audioPlaying_ = true;
            SetTimer(hostHwnd_, audioUnloadTimerId_, 250, nullptr);
            return;
        }
    }
    UnloadAudio();
}

void StatusFeedback::UnloadAudio() {
    if (hostHwnd_ && audioUnloadTimerId_) KillTimer(hostHwnd_, audioUnloadTimerId_);
    if (hWinmm_) {
        using PFN_PlaySoundW = BOOL(WINAPI*)(LPCWSTR, HMODULE, DWORD);
        PFN_PlaySoundW fn = nullptr;
        if (FARPROC r = GetProcAddress(hWinmm_, "PlaySoundW")) memcpy(&fn, &r, sizeof(fn));
        if (fn) fn(nullptr, nullptr, 0);
        FreeLibrary(hWinmm_);
        hWinmm_ = nullptr;
    }
    std::vector<uint8_t>().swap(wavBuf_);
    audioPlaying_ = false;
}
