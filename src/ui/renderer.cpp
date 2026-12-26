/* CursorLock - ui/renderer.cpp | 单路径 Apple G2 连续曲率 + 指针交换零卡顿 + 原生 ClearType 光学居中排版 */
#include "renderer.h"
#include "theme.h"
#include "../core/hotkey.h"
#include "../core/i18n.h"
#include <delayimp.h>
#include <objidl.h>
#include <gdiplus.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <utility>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "delayimp.lib")

/* 语义化字号与字重（对标 Apple / Linear / Raycast / Win11 Fluent：Regular 400 + Semibold 600，弃用厚重 700 滥用） */
enum FontIdx {
    F_BODY,      /* 13.0 Regular  : 行标签、搜索文本 */
    F_BTN_REG,   /* 12.2 Regular  : 次按钮、未激活顶栏标签 */
    F_BTN_SEMI,  /* 12.2 Semibold : 激活顶栏、主按钮、热键按钮、活跃进程名 */
    F_SEC,       /* 11.5 Semibold : 分组标题（弱于行正文形成层次） */
    F_SUB,       /* 11.5 Regular  : 副标题、提示、窗口标题、计数 */
    F_CAP_REG,   /* 11.2 Regular  : 未激活分段项 */
    F_CAP_SEMI,  /* 11.2 Semibold : 激活分段项、状态徽章 */
    F_NUM,       /* 11.8 Semibold : 数字步进器与键帽（始终用 Segoe UI Variable Semibold） */
    F_CNT
};

struct CachedFonts {
    HDC   mdc = nullptr;
    HFONT hf[F_CNT] = {};
    int   tmH[F_CNT] = {};
    float capMid[F_CNT] = {}; /* 实测可见墨水（大写/汉字体，不含下伸部）垂直光学中心 */
    float dpi = 96.0f;
    bool  english = false;

    static bool HasFont(HDC dc, const wchar_t* face) {
        HFONT f = CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
        if (!f) return false;
        HGDIOBJ old = SelectObject(dc, f);
        wchar_t got[64] = {}; GetTextFaceW(dc, 64, got);
        SelectObject(dc, old); DeleteObject(f);
        return _wcsicmp(got, face) == 0;
    }

    /* 在 96x48 临时 DIB 上实测该字号当前 DPI 的真实墨水纵心，彻底消除各字体/各 DPI 偏高偏低 */
    void MeasureOpticalMid(HDC scr, int idx, const wchar_t* sample) {
        BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), 96, -48, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
        void* bits = nullptr;
        HBITMAP bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bm || !bits) { if (bm) DeleteObject(bm); capMid[idx] = tmH[idx] * 0.5f; return; }
        HGDIOBJ ob = SelectObject(mdc, bm), of = SelectObject(mdc, hf[idx]);
        memset(bits, 0, 96 * 48 * 4);
        SetBkMode(mdc, TRANSPARENT); SetTextColor(mdc, RGB(255, 255, 255));
        TextOutW(mdc, 4, 8, sample, (int)wcslen(sample));
        GdiFlush();
        const DWORD* p = (const DWORD*)bits;
        int mn = 999, mx = -1;
        for (int y = 0; y < 48; ++y) for (int x = 0; x < 96; ++x) {
            DWORD c = p[y * 96 + x];
            if ((((c >> 16) & 255u) + ((c >> 8) & 255u) + (c & 255u)) > 120u) { if (y < mn) mn = y; if (y > mx) mx = y; }
        }
        SelectObject(mdc, of); SelectObject(mdc, ob); DeleteObject(bm);
        capMid[idx] = (mx >= mn) ? ((float)(mn + mx - 16) * 0.5f) : (tmH[idx] * 0.5f);
    }

    CachedFonts(float d, bool en) : dpi(d > 0 ? d : 96.0f), english(en) {
        HDC scr = GetDC(nullptr);
        mdc = CreateCompatibleDC(scr);
        const bool hasVar     = HasFont(mdc, L"Segoe UI Variable Text");
        const bool hasVarSemi = HasFont(mdc, L"Segoe UI Variable Text Semibold");
        const bool hasUiSemi  = HasFont(mdc, L"Segoe UI Semibold");
        const wchar_t* latinReg  = hasVar ? L"Segoe UI Variable Text" : L"Segoe UI";
        const wchar_t* latinSemi = hasVarSemi ? L"Segoe UI Variable Text Semibold" : (hasUiSemi ? L"Segoe UI Semibold" : latinReg);
        const int      latinSW   = (hasVarSemi || hasUiSemi) ? FW_NORMAL : FW_SEMIBOLD;
        const wchar_t* uiReg     = en ? latinReg  : L"Microsoft YaHei UI";
        const wchar_t* uiSemi    = en ? latinSemi : L"Microsoft YaHei UI";
        const int      uiSW      = en ? latinSW   : FW_BOLD;

        struct Spec { float dip; const wchar_t* face; int weight; const wchar_t* probe; };
        const wchar_t* prb = en ? L"H0" : L"设H";
        const Spec sp[F_CNT] = {
            { 13.0f, uiReg,     FW_NORMAL, prb   },
            { 12.2f, uiReg,     FW_NORMAL, prb   },
            { 12.2f, uiSemi,    uiSW,      prb   },
            { 11.5f, uiSemi,    uiSW,      prb   },
            { 11.5f, uiReg,     FW_NORMAL, prb   },
            { 11.2f, uiReg,     FW_NORMAL, prb   },
            { 11.2f, uiSemi,    uiSW,      prb   },
            { 11.8f, latinSemi, latinSW,   L"H0" }
        };
        const float sc = dpi / 96.0f;
        for (int i = 0; i < F_CNT; ++i) {
            const int px = (int)floorf(sp[i].dip * sc + 0.5f);
            hf[i] = CreateFontW(-px, 0, 0, 0, sp[i].weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, sp[i].face);
            HGDIOBJ of = SelectObject(mdc, hf[i]);
            TEXTMETRICW tm = {}; GetTextMetricsW(mdc, &tm); tmH[i] = tm.tmHeight;
            SelectObject(mdc, of);
            MeasureOpticalMid(scr, i, sp[i].probe);
        }
        ReleaseDC(nullptr, scr);
    }

    ~CachedFonts() {
        for (auto& f : hf) if (f) { DeleteObject(f); f = nullptr; }
        if (mdc) { DeleteDC(mdc); mdc = nullptr; }
    }

    float MeasureDip(const std::wstring& s, FontIdx fi) const {
        if (s.empty() || !hf[fi] || !mdc) return 0.0f;
        HGDIOBJ old = SelectObject(mdc, hf[fi]);
        SIZE sz = {}; GetTextExtentPoint32W(mdc, s.c_str(), (int)s.size(), &sz);
        SelectObject(mdc, old);
        return (float)sz.cx * 96.0f / dpi;
    }
};

namespace {
using namespace Gdiplus;
using namespace ui_geom;

enum AlignIdx { A_L, A_C, A_R };

struct TextCmd {
    std::wstring s;
    FontIdx  fi;
    UiRect   r;
    UiRect   clip;
    COLORREF col;
    AlignIdx ai;
    bool     hasClip;
    bool     pathEllipsis;
};

struct TextBatch {
    std::vector<TextCmd> cmds;
    UiRect curClip = {};
    bool   hasClip = false;

    void SetClip(const UiRect& r) { curClip = r; hasClip = true; }
    void ClearClip() { hasClip = false; }

    void Add(const std::wstring& s, FontIdx fi, const UiRect& r, COLORREF col, AlignIdx ai = A_L, bool pathEllipsis = false) {
        if (s.empty() || r.Width() <= 1.0f || r.Height() <= 1.0f) return;
        cmds.push_back({ s, fi, r, curClip, col, ai, hasClip, pathEllipsis });
    }

    void Flush(HDC dc, const CachedFonts& fs, float scale) const {
        if (cmds.empty()) return;
        auto px = [scale](float v) { return (int)floorf(v * scale + 0.5f); };
        SetBkMode(dc, TRANSPARENT);
        HGDIOBJ origFont = GetCurrentObject(dc, OBJ_FONT);
        FontIdx curF = F_CNT;
        for (const auto& c : cmds) {
            if (!fs.hf[c.fi]) continue;
            if (c.fi != curF) { SelectObject(dc, fs.hf[c.fi]); curF = c.fi; }
            SetTextColor(dc, c.col);
            const int l = px(c.r.l), t = px(c.r.t), r = px(c.r.r), b = px(c.r.b);
            const int topY = (int)floorf(((float)(t + b) * 0.5f) - fs.capMid[c.fi] + 0.5f);
            RECT dr = { l, topY, r, topY + fs.tmH[c.fi] + 4 };
            int saved = 0;
            if (c.hasClip) {
                saved = SaveDC(dc);
                IntersectClipRect(dc, px(c.clip.l), px(c.clip.t), px(c.clip.r), px(c.clip.b));
            }
            const UINT fl = (c.ai == A_C ? DT_CENTER : (c.ai == A_R ? DT_RIGHT : DT_LEFT))
                          | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | (c.pathEllipsis ? DT_PATH_ELLIPSIS : DT_END_ELLIPSIS);
            DrawTextW(dc, c.s.c_str(), (int)c.s.size(), &dr, fl);
            if (saved) RestoreDC(dc, saved);
        }
        SelectObject(dc, origFont);
    }
};

inline Color  C(uint32_t c) { return Color((ARGB)c); }
inline float  Clamp01(float v) { return v < 0 ? 0.0f : (v > 1 ? 1.0f : v); }
inline BYTE   LerpCh(uint32_t a, uint32_t b, float t) { return (BYTE)((float)(a & 255u) + ((float)(b & 255u) - (float)(a & 255u)) * t + 0.5f); }
inline Color  WithA(uint32_t c, uint8_t a) { return Color(a, (BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c); }
inline UiRect ShiftY(const UiRect& r, float dy) { return { r.l, r.t + dy, r.r, r.b + dy }; }
inline COLORREF LerpCR(uint32_t a, uint32_t b, float t) { t = Clamp01(t); return RGB(LerpCh(a >> 16, b >> 16, t), LerpCh(a >> 8, b >> 8, t), LerpCh(a, b, t)); }
inline Color    LerpC (uint32_t a, uint32_t b, float t) { t = Clamp01(t); return Color(LerpCh(a >> 24, b >> 24, t), LerpCh(a >> 16, b >> 16, t), LerpCh(a >> 8, b >> 8, t), LerpCh(a, b, t)); }
inline COLORREF CR(uint32_t c) { return theme::ToColorRef(c); }
inline void     RoundCaps(Pen& pen) { pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound); }

void SetupG(Graphics& g, float scale) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    if (scale != 1.0f) g.ScaleTransform(scale, scale);
}

/* Apple 严格 G2 连续曲率路径（4 角旋转统一实现，κ(0)≡0 且 κ(1)≡1/r） */
void AddSquircle(GraphicsPath& path, float x, float y, float w, float h, float r) {
    if (w <= 0 || h <= 0) return;
    const float hm = (w < h ? w : h) * 0.5f;
    if (r <= 0.25f) { path.AddRectangle(RectF(x, y, w, h)); return; }
    if (r >= hm * 0.94f) {
        const float d = hm * 2.0f;
        if (w >= h) { path.AddArc(x, y, d, d, 90, 180); path.AddArc(x + w - d, y, d, d, 270, 180); }
        else        { path.AddArc(x, y, d, d, 180, 180); path.AddArc(x, y + h - d, d, d, 0, 180); }
        path.CloseFigure(); return;
    }
    const AppleG2Corner c = ComputeAppleG2Corner(r, 0.65f, hm);
    const float rX = x + w, bY = y + h, d = c.r * 2.0f, sw = 90.0f - 2.0f * c.betaDeg;
    struct Corner { float vx, vy, ix, iy, ox, oy, ax, ay, ang; };
    const Corner ks[4] = { { rX, y, 1, 0, 0, 1, rX - d, y, 270 }, { rX, bY, 0, 1, -1, 0, rX - d, bY - d, 0 },
                           { x, bY, -1, 0, 0, -1, x, bY - d, 90 }, { x, y, 0, -1, 1, 0, x, y, 180 } };
    path.StartFigure();
    for (const auto& k : ks) {
        if (c.isExactArc) { path.AddArc(k.ax, k.ay, d, d, k.ang, 90.0f); continue; }
        auto px = [&](float u, float v) { return k.vx + u * k.ix + v * k.ox; };
        auto py = [&](float u, float v) { return k.vy + u * k.iy + v * k.oy; };
        path.AddBezier(px(-c.p, 0), py(-c.p, 0), px(c.x1, 0), py(c.x1, 0), px(c.x2, 0), py(c.x2, 0), px(c.p3x, c.p3y), py(c.p3x, c.p3y));
        path.AddArc(k.ax, k.ay, d, d, k.ang + c.betaDeg, sw);
        path.AddBezier(px(-c.p3y, -c.p3x), py(-c.p3y, -c.p3x), px(0, -c.x2), py(0, -c.x2), px(0, -c.x1), py(0, -c.x1), px(0, c.p), py(0, c.p));
    }
    path.CloseFigure();
}

void DrawBox(Graphics& g, const UiRect& r, float rad, uint32_t fill, uint32_t border = 0, float bw = 1.0f, uint32_t topHi = 0) {
    const float ins = border ? 0.5f : 0.0f;
    GraphicsPath p; AddSquircle(p, r.l + ins, r.t + ins, r.Width() - ins * 2.0f, r.Height() - ins * 2.0f, rad);
    if (fill)   { SolidBrush br(C(fill)); g.FillPath(&br, &p); }
    if (border) { Pen pen(C(border), bw); g.DrawPath(&pen, &p); }
    if (topHi) {
        const float hi = rad * 1.65f;
        if (r.Width() > hi * 2.0f + 4.0f) { Pen hp(C(topHi), 1.0f); g.DrawLine(&hp, r.l + hi, r.t + 1.0f, r.r - hi, r.t + 1.0f); }
    }
}

void DrawCard(Graphics& g, const UiRect& r, const theme::Palette& p) { DrawBox(g, r, kCardRadius, p.card, p.cardBorder, 1.0f, p.isDark ? p.topHi : 0); }

void DrawCloseBtn(Graphics& g, const UiRect& r, float rad, bool hov, uint32_t idleBg, const theme::Palette& p) {
    const float cx = (r.l + r.r) * 0.5f, cy = (r.t + r.b) * 0.5f, d = rad * 0.38f;
    SolidBrush cb(C(hov ? p.cardPress : idleBg)); g.FillEllipse(&cb, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);
    Pen xp(C(hov ? p.txt1 : p.txt2), 1.35f); RoundCaps(xp);
    g.DrawLine(&xp, cx - d, cy - d, cx + d, cy + d); g.DrawLine(&xp, cx + d, cy - d, cx - d, cy + d);
}

void DrawScrollBar(Graphics& g, float rx, const UiRect& vp, float ch, float sc, const theme::Palette& p) {
    const float vh = vp.Height(); if (ch <= vh + 1.0f) return;
    float th = vh * (vh / ch); if (th < 24.0f) th = 24.0f;
    const float ty = vp.t + 4.0f + (vh - 8.0f - th) * (sc / (ch - vh));
    DrawBox(g, { rx - 3.5f, ty, rx, ty + th }, 2.0f, p.scrollThumb);
}

void DrawSwitch(Graphics& g, const UiRect& r, float sp, bool hov, const theme::Palette& p) {
    const float rad = r.Height() * 0.5f, d = r.Height() - 4.0f;
    GraphicsPath gp; AddSquircle(gp, r.l, r.t, r.Width(), r.Height(), rad);
    SolidBrush tr(LerpC(p.swOff, p.swOn, sp)); g.FillPath(&tr, &gp);
    if (hov) { Pen hp(WithA(p.txt1, p.isDark ? 36 : 24), 1.0f); g.DrawPath(&hp, &gp); }
    const float cl = sp < -0.04f ? -0.04f : (sp > 1.04f ? 1.04f : sp);
    const float kx = r.l + 2.0f + (r.Width() - d - 4.0f) * cl, ky = r.t + 2.0f;
    SolidBrush sh(Color(p.isDark ? 72 : 34, 0, 0, 0)), kb(C(p.swKnob));
    g.FillEllipse(&sh, kx, ky + 0.9f, d, d); g.FillEllipse(&kb, kx, ky, d, d);
}

void DrawStepper(Graphics& g, TextBatch& tb, const StepperRects& st, uint32_t val, uint32_t lo, uint32_t hi,
                 ControlId idM, ControlId idP, const RenderModel& m, const theme::Palette& p) {
    const bool dm = val <= lo, dp = val >= hi;
    DrawBox(g, st.box, 8.0f, p.cardElev, p.cardBorder);
    if (!dm && (m.hoverCtrl == idM || m.pressCtrl == idM)) DrawBox(g, { st.minus.l + 1, st.minus.t + 1, st.minus.r, st.minus.b - 1 }, 7.0f, m.pressCtrl == idM ? p.cardPress : p.cardHover);
    if (!dp && (m.hoverCtrl == idP || m.pressCtrl == idP)) DrawBox(g, { st.plus.l, st.plus.t + 1, st.plus.r - 1, st.plus.b - 1 }, 7.0f, m.pressCtrl == idP ? p.cardPress : p.cardHover);
    Pen div(C(p.divider), 1.0f), pm(C(dm ? p.txt3 : p.txt1), 1.5f), pp(C(dp ? p.txt3 : p.txt1), 1.5f);
    RoundCaps(pm); RoundCaps(pp);
    g.DrawLine(&div, st.minus.r, st.box.t + 5, st.minus.r, st.box.b - 5); g.DrawLine(&div, st.plus.l, st.box.t + 5, st.plus.l, st.box.b - 5);
    const float cy = (st.box.t + st.box.b) * 0.5f, mx = (st.minus.l + st.minus.r) * 0.5f, px = (st.plus.l + st.plus.r) * 0.5f;
    g.DrawLine(&pm, mx - 4.2f, cy, mx + 4.2f, cy); g.DrawLine(&pp, px - 4.2f, cy, px + 4.2f, cy); g.DrawLine(&pp, px, cy - 4.2f, px, cy + 4.2f);
    wchar_t buf[24]; swprintf_s(buf, 24, L"%u ms", val);
    tb.Add(buf, F_NUM, st.value, CR(p.txt1), A_C);
}

void DrawTopBar(Graphics& g, TextBatch& tb, const RenderModel& m, const theme::Palette& p) {
    const UiLayout& lay = *m.layout;
    const auto& tr = i18n::Get(m.cfg->lang == LangMode::EnUS);
    DrawBox(g, lay.segTrack, 10.0f, p.segTrack, p.cardBorder);
    const float t = m.anim ? m.anim->tabPos : (m.tab == ActiveTab::Settings ? 1.0f : 0.0f), tc = Clamp01(t);
    const float tl = lay.tabLock.l + (lay.tabSettings.l - lay.tabLock.l) * t;
    const UiRect th = { tl, lay.tabLock.t, tl + lay.tabLock.Width(), lay.tabLock.b };
    if (!p.isDark) DrawBox(g, ShiftY(th, 1.0f), 8.0f, 0x16000000u);
    DrawBox(g, th, 8.0f, p.segThumb, p.segBorder);
    tb.Add(tr.tabLock,     tc < 0.5f ? F_BTN_SEMI : F_BTN_REG, lay.tabLock,     LerpCR(p.txt1, p.txt2, tc), A_C);
    tb.Add(tr.tabSettings, tc >= 0.5f ? F_BTN_SEMI : F_BTN_REG, lay.tabSettings, LerpCR(p.txt2, p.txt1, tc), A_C);
}

void DrawLockBody(Graphics& g, TextBatch& tb, const CachedFonts& fs, const RenderModel& m, const theme::Palette& p) {
    const UiLayout& lay = *m.layout; const Settings& cfg = *m.cfg; const GuidanceOutput& gd = *m.guidance;
    const bool en = cfg.lang == LangMode::EnUS; const auto& tr = i18n::Get(en);
    static const int kTones[6] = { 0, 1, 1, 2, 2, 3 };
    const int si = gd.state == UiState::Locked ? 0 : gd.state == UiState::TempUnlock ? 1 : gd.state == UiState::TargetNotRunning ? 2
                 : gd.state == UiState::Disabled ? 3 : gd.state == UiState::NoTarget ? 4 : 5;
    const int tone = kTones[si]; const uint32_t dotCol = p.stDot[tone];
    DrawCard(g, lay.heroCard, p);

    /* Status emblem */
    {
        const UiRect& r = lay.heroIcon; const float cx = (r.l + r.r) * 0.5f, cy = (r.t + r.b) * 0.5f;
        if (p.isDark) {
            GraphicsPath gp; gp.AddEllipse(cx - 30.0f, cy - 30.0f, 60.0f, 60.0f);
            PathGradientBrush pgb(&gp); pgb.SetCenterPoint(PointF(cx, cy)); pgb.SetCenterColor(WithA(dotCol, 30));
            Color surr(0, 0, 0, 0); INT n = 1; pgb.SetSurroundColors(&surr, &n); g.FillPath(&pgb, &gp);
        }
        SolidBrush bg(C(p.stBg[tone])), fg(C(dotCol));
        Pen ring(WithA(dotCol, p.isDark ? 72 : 52), 1.0f), pen(C(dotCol), 1.7f); RoundCaps(pen);
        g.FillEllipse(&bg, r.l, r.t, r.Width(), r.Height());
        g.DrawEllipse(&ring, r.l + 0.5f, r.t + 0.5f, r.Width() - 1.0f, r.Height() - 1.0f);
        if (si == 0) {
            g.DrawEllipse(&pen, cx - 7.5f, cy - 7.5f, 15.0f, 15.0f); g.FillEllipse(&fg, cx - 2.4f, cy - 2.4f, 4.8f, 4.8f);
            g.DrawLine(&pen, cx - 11.0f, cy, cx - 7.5f, cy); g.DrawLine(&pen, cx + 7.5f, cy, cx + 11.0f, cy);
            g.DrawLine(&pen, cx, cy - 11.0f, cx, cy - 7.5f); g.DrawLine(&pen, cx, cy + 7.5f, cx, cy + 11.0f);
        } else {
            g.DrawEllipse(&pen, cx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
            if (tone == 1)      { g.DrawLine(&pen, cx, cy - 4.2f, cx, cy + 0.8f); g.FillEllipse(&fg, cx - 1.15f, cy + 3.2f, 2.3f, 2.3f); }
            else if (tone == 2) { g.DrawLine(&pen, cx - 4.8f, cy - 4.8f, cx + 4.8f, cy + 4.8f); }
            else                { g.DrawLine(&pen, cx - 2.6f, cy - 3.6f, cx - 2.6f, cy + 3.6f); g.DrawLine(&pen, cx + 2.6f, cy - 3.6f, cx + 2.6f, cy + 3.6f); }
        }
    }

    /* 精确左右对称的状态徽章（左 9 + 圆点 6 + 间距 6 + 文字 + 右 10） */
    const float txL = lay.heroIcon.r + 12.0f, txR = lay.masterSwitch.l - 12.0f;
    const float badgeTextW = fs.MeasureDip(tr.badges[si], F_CAP_SEMI);
    const UiRect bR = { txL, lay.heroCard.t + 9.0f, txL + 21.0f + badgeTextW + 10.0f, lay.heroCard.t + 29.0f };
    DrawBox(g, bR, 10.0f, p.stBg[tone]);
    SolidBrush dot(C(dotCol)); g.FillEllipse(&dot, bR.l + 9.0f, bR.t + 7.0f, 6.0f, 6.0f);
    tb.Add(tr.badges[si], F_CAP_SEMI, { bR.l + 21.0f, bR.t, bR.r - 6.0f, bR.b }, CR(p.stFg[tone]), A_L);

    /* 右侧快捷快速锁定 / 退出胶囊按钮 */
    const UiRect qlR = UiRenderer::HeroQuickLockPillRect(lay, m.quickLockActive, en);
    if (qlR.Width() > 1.0f && qlR.l > bR.r + 6.0f) {
        const uint32_t qBg = m.quickLockActive
            ? (m.pressQuickLock ? p.cardPress : (m.hoverQuickLock ? p.cardHover : p.stBg[1]))
            : (m.pressQuickLock ? p.cardPress : (m.hoverQuickLock ? p.cardHover : p.cardElev));
        const uint32_t qBd = m.quickLockActive ? (p.isDark ? 0x55FF9F0Au : 0x55F59E0Bu) : p.cardBorder;
        const uint32_t qFg = m.quickLockActive ? p.stFg[1] : (m.hoverQuickLock ? p.txt1 : p.txt2);
        DrawBox(g, qlR, 10.0f, qBg, qBd, 1.0f);
        tb.Add(m.quickLockActive ? tr.quickLockExit : tr.quickLockEnter,
               m.quickLockActive ? F_CAP_SEMI : F_CAP_REG, qlR, CR(qFg), A_C);
    }

    std::wstring sub = si == 3 ? tr.disabledSub : gd.text;
    if (si != 3) if (size_t sep = gd.text.find(L"·"); sep != std::wstring::npos) {
        size_t pos = sep + 1; while (pos < gd.text.size() && (gd.text[pos] == L' ' || gd.text[pos] == L'\x3000')) ++pos;
        if (pos < gd.text.size()) sub = gd.text.substr(pos);
    }
    tb.Add(sub, F_SUB, { txL, lay.heroCard.t + 32.0f, txR, lay.heroDividerY - 4.0f }, CR(p.txt2), A_L);
    DrawSwitch(g, lay.masterSwitch, m.anim ? m.anim->swPos[0] : (cfg.enabled ? 1.0f : 0.0f), m.hoverCtrl == ControlId::MasterSwitch, p);

    Pen div(C(p.divider), 1.0f);
    g.DrawLine(&div, lay.heroCard.l + kCardPadX, lay.heroDividerY, lay.heroCard.r - kCardPadX, lay.heroDividerY);

    /* Keycaps strip */
    {
        const UiRect& st = lay.heroHotkeyStrip; float x = st.l, y = st.t, h = st.Height();
        const float pw = fs.MeasureDip(tr.unlockPrefix, F_SUB) + 8.0f;
        tb.Add(tr.unlockPrefix, F_SUB, { x, y, x + pw, y + h }, CR(p.txt2), A_L); x += pw;
        wchar_t tbuf[64]; swprintf_s(tbuf, 64, tr.unlockTailFmt, cfg.holdMs);
        const std::wstring tail(tbuf), hk = HotkeyText(cfg.hotkeyMods, cfg.hotkeyVk, en);
        const float lim = st.r - fs.MeasureDip(tail, F_SUB) - 10.0f;
        for (size_t pos = 0, idx = 0; ; ++idx) {
            const size_t sep = hk.find(L" + ", pos);
            const std::wstring cap = sep == std::wstring::npos ? hk.substr(pos) : hk.substr(pos, sep - pos);
            float cw = fs.MeasureDip(cap, F_NUM) + 16.0f; if (cw < 28.0f) cw = 28.0f;
            if (idx > 0 && x + 13.0f + cw > lim) break;
            if (idx > 0) { tb.Add(L"+", F_SUB, { x, y, x + 13.0f, y + h }, CR(p.txt3), A_C); x += 13.0f; }
            if (cw > lim - x && lim - x > 24.0f) cw = lim - x;
            const UiRect cr = { x, y + 2.0f, x + cw, y + h - 2.0f };
            DrawBox(g, ShiftY(cr, 1.0f), kKeycapRadius, p.capSh);
            GraphicsPath kp; AddSquircle(kp, cr.l + 0.5f, cr.t + 0.5f, cr.Width() - 1.0f, cr.Height() - 1.0f, kKeycapRadius);
            LinearGradientBrush lgb(PointF(cr.l, cr.t), PointF(cr.l, cr.b), C(p.capTop), C(p.capBot));
            Pen kpen(C(p.capBorder), 1.0f); g.FillPath(&lgb, &kp); g.DrawPath(&kpen, &kp);
            tb.Add(cap, F_NUM, cr, CR(p.txt1), A_C); x += cw + 3.0f;
            if (sep == std::wstring::npos) break; pos = sep + 3;
        }
        if (x + 20.0f < st.r) tb.Add(tail, F_SUB, { x + 5.0f, y, st.r, y + h }, CR(p.txt2), A_L);
    }
    if (!gd.hint.empty()) tb.Add(gd.hint, F_SUB, lay.heroHintStrip, CR(p.stFg[tone]), A_L);

    /* List header, card & search box */
    tb.Add(cfg.exactMatch ? tr.procHdrExact : tr.procHdrSub, F_SEC, { lay.listCard.l + 2.0f, lay.procHeaderY, lay.listCard.l + 195.0f, lay.procHeaderY + 18.0f }, CR(p.txt2), A_L);
    wchar_t cb[64]; swprintf_s(cb, 64, tr.procCountFmt, cfg.keywords.size(), m.runningCount);
    tb.Add(cb, F_SUB, { lay.listCard.r - 190.0f, lay.procHeaderY, lay.listCard.r - 2.0f, lay.procHeaderY + 18.0f }, CR(p.txt3), A_R);
    DrawCard(g, lay.listCard, p);

    const UiRect& sb = lay.searchBox;
    {
        const float cx = sb.l + 18.0f, cy = (sb.t + sb.b) * 0.5f;
        Pen sp(C(m.searchFocused ? p.accent : p.txt3), 1.4f); RoundCaps(sp);
        g.DrawEllipse(&sp, cx - 4.8f, cy - 4.8f, 8.0f, 8.0f); g.DrawLine(&sp, cx + 2.2f, cy + 2.2f, cx + 5.2f, cy + 5.2f);
    }
    const UiRect sTR = { sb.l + 32.0f, sb.t, m.searchQuery.empty() ? sb.r - 12.0f : lay.searchClear.l - 4.0f, sb.b };
    tb.Add(m.searchQuery.empty() ? (m.searchFocused ? tr.searchActive : tr.searchHint) : m.searchQuery,
           m.searchQuery.empty() ? F_SUB : F_BODY, sTR, CR(m.searchQuery.empty() ? p.txt3 : p.txt1), A_L);
    if (m.searchFocused) {
        const float cx = sTR.l + fs.MeasureDip(m.searchQuery, F_BODY) + 1.0f;
        if (cx < sTR.r - 2.0f) { Pen cp(C(p.accent), 1.4f); g.DrawLine(&cp, cx, sb.t + 9.0f, cx, sb.b - 9.0f); }
    }
    if (!m.searchQuery.empty()) DrawCloseBtn(g, lay.searchClear, 8.0f, m.hoverCtrl == ControlId::SearchClear, p.cardElev, p);
    Pen sDiv(C(m.searchFocused ? p.accent : p.divider), 1.0f); g.DrawLine(&sDiv, sb.l + 10.0f, sb.b, sb.r - 10.0f, sb.b);

    /* Virtualized process rows */
    GraphicsState clip = g.Save(); const UiRect& vp = lay.listViewport;
    g.SetClip(RectF(vp.l, vp.t, vp.Width(), vp.Height()));
    tb.SetClip(vp);
    const size_t vc = m.visibleOrder ? m.visibleOrder->size() : 0;
    if (!vc) tb.Add(m.searchQuery.empty() ? tr.emptyNoWin : tr.emptyNoMatch, F_SUB, vp, CR(p.txt3), A_C);
    else if (m.rows && m.rowChecked) {
        for (size_t vi = 0; vi < vc; ++vi) {
            const float y0 = vp.t + (float)vi * kRowHeight - m.listScrollY, y1 = y0 + kRowHeight;
            if (y1 < vp.t || y0 > vp.b) continue;
            const size_t ri = (*m.visibleOrder)[vi]; if (ri >= m.rows->size()) continue;
            const ProcEntry& e = (*m.rows)[ri]; const bool chk = ri < m.rowChecked->size() && (*m.rowChecked)[ri];
            const bool prs = m.pressCtrl == ControlId::ProcRow && m.pressRow == (int)vi;
            const bool hov = m.hoverCtrl == ControlId::ProcRow && m.hoverRow == (int)vi;
            const bool sel = m.showFocusRing && m.focusCtrl == ControlId::ProcList && m.selectedRow == (int)vi;
            if (prs || hov || sel) DrawBox(g, { vp.l + 5, y0 + 2, vp.r - 5, y1 - 2 }, 9.0f, prs ? p.cardPress : p.cardHover, sel ? p.focus : 0, 1.4f);
            if (vi > 0) {
                const size_t pi = (*m.visibleOrder)[vi - 1];
                g.DrawLine(&div, (pi < m.rowChecked->size() && (*m.rowChecked)[pi] && !chk) ? vp.l + 12 : vp.l + 42, y0, vp.r - 12, y0);
            }
            const float cy = (y0 + y1) * 0.5f; const UiRect cbr = { vp.l + 13, cy - 8.5f, vp.l + 30, cy + 8.5f };
            DrawBox(g, cbr, 5.5f, chk ? p.accent : p.cardElev, chk ? 0 : p.secBorder, 1.2f);
            if (chk) {
                Pen ck(Color(255, 255, 255, 255), 1.8f); RoundCaps(ck); ck.SetLineJoin(LineJoinRound);
                PointF pts[3] = { { cbr.l + 4.25f, cbr.t + 8.84f }, { cbr.l + 7.48f, cbr.t + 12.24f }, { cbr.l + 13.09f, cbr.t + 5.10f } };
                g.DrawLines(&ck, pts, 3);
            }
            if (!e.icon.bgra.empty() && e.icon.width > 0 && e.icon.height > 0) {
                Bitmap bm(e.icon.width, e.icon.height, e.icon.width * 4, PixelFormat32bppPARGB, const_cast<BYTE*>(reinterpret_cast<const BYTE*>(e.icon.bgra.data())));
                g.DrawImage(&bm, RectF(vp.l + 40, cy - 9.5f, 19, 19));
            }
            const float nl = vp.l + 68, nw = (vp.r - nl) * 0.44f;
            tb.Add(e.name, (e.running || chk) ? F_BTN_SEMI : F_BODY, { nl, y0, nl + nw, y1 }, CR(e.running ? p.txt1 : p.txt3), A_L);
            tb.Add(e.title, F_SUB, { nl + nw + 8, y0, vp.r - 12, y1 }, CR(e.running ? p.txt2 : p.txt3), A_L);
        }
        DrawScrollBar(g, vp.r - 2.0f, vp, lay.listContentH, m.listScrollY, p);
    }
    tb.ClearClip();
    g.Restore(clip);

    struct Btn { UiRect r; const wchar_t* s; ControlId id; bool pri, dis; };
    for (const auto& b : { Btn{ lay.btnRefresh, tr.btnRefresh, ControlId::BtnRefresh, false, false },
                           Btn{ lay.btnAddFile, tr.btnAdd,     ControlId::BtnAddFile, true,  false },
                           Btn{ lay.btnClear,   tr.btnClear,   ControlId::BtnClear,   false, cfg.keywords.empty() } }) {
        uint32_t bg = b.dis ? p.cardElev : (m.pressCtrl == b.id ? (b.pri ? p.priPrs : p.secPrs)
                    : (m.hoverCtrl == b.id ? (b.pri ? p.priHov : p.secHov) : (b.pri ? p.priBg : p.secBg)));
        DrawBox(g, b.r, kBtnRadius, bg, (!b.pri || b.dis) ? (b.dis ? p.cardBorder : p.secBorder) : 0, 1.0f, (p.isDark && !b.pri && !b.dis) ? p.topHi : 0);
        tb.Add(b.s, b.pri ? F_BTN_SEMI : F_BTN_REG, b.r, CR(b.dis ? p.txt3 : (b.pri ? p.priFg : p.txt1)), A_C);
    }
}

void DrawSettingsBody(Graphics& g, TextBatch& tb, const CachedFonts& fs, const RenderModel& m, const theme::Palette& p) {
    const UiLayout& lay = *m.layout; const Settings& cfg = *m.cfg; const float sc = m.settingsScrollY, px = kCardPadX;
    const bool en = cfg.lang == LangMode::EnUS; const auto& tr = i18n::Get(en);
    auto S  = [sc](const UiRect& r) { return ShiftY(r, -sc); };
    auto SS = [sc](const StepperRects& s) -> StepperRects { return { ShiftY(s.box, -sc), ShiftY(s.minus, -sc), ShiftY(s.value, -sc), ShiftY(s.plus, -sc) }; };
    GraphicsState clip = g.Save();
    g.SetClip(RectF(lay.settingsViewport.l, lay.settingsViewport.t, lay.settingsViewport.Width(), lay.settingsViewport.Height()));
    tb.SetClip(lay.settingsViewport);
    Pen div(C(p.divider), 1.0f);
    auto Div = [&](const UiRect& r) { g.DrawLine(&div, r.l + px, r.t, r.r - px, r.t); };
    auto Sec = [&](const wchar_t* s, const UiRect& card, float y) {
        tb.Add(s, F_SEC, { card.l + 2, y - sc, card.r, y - sc + 18 }, CR(p.txt2), A_L); DrawCard(g, S(card), p);
    };
    auto HkBtn = [&](const UiRect& rowR, const UiRect& btnR, const wchar_t* lbl, int cid, ControlId id, const std::wstring& val, bool hasV, const UiRect* clrR, ControlId clrId, bool dTop) {
        if (dTop) Div(rowR);
        tb.Add(lbl, F_BODY, { rowR.l + px, rowR.t, btnR.l - 8, rowR.b }, CR(p.txt1), A_L);
        const bool cap = m.captureTarget == cid, prs = m.pressCtrl == id;
        const bool clrHov = clrR && clrId != ControlId::None && m.hoverCtrl == clrId;
        const bool hov = m.hoverCtrl == id || clrHov;
        DrawBox(g, btnR, kBtnRadius, cap ? p.cardHover : (prs ? p.cardPress : (hov ? p.cardHover : p.cardElev)), cap ? p.accent : p.cardBorder, cap ? 1.5f : 1.0f);
        const std::wstring txt = cap ? (m.capturePreview.empty() ? ((cid == 2 || cid == 3) ? tr.capKbPrompt : tr.capPrompt) : m.capturePreview) : val;
        const FontIdx fi = (hasV && !cap) ? F_NUM : F_BTN_REG;
        tb.Add(txt, fi, (clrR && hasV && !cap) ? UiRect{ btnR.l + 4, btnR.t, clrR->l, btnR.b } : btnR, CR(cap ? p.accent : (hasV ? p.txt1 : p.txt3)), A_C);
        if (clrR && hasV && !cap) DrawCloseBtn(g, *clrR, 7.5f, clrHov, p.cardHover, p);
    };
    auto StepRow = [&](const UiRect& r, const StepperRects& s, const wchar_t* lbl, uint32_t v, uint32_t lo, uint32_t hi, ControlId idM, ControlId idP, bool dTop) {
        if (dTop) Div(r);
        tb.Add(lbl, F_BODY, { r.l + px, r.t, s.box.l - 8, r.b }, CR(p.txt1), A_L);
        DrawStepper(g, tb, s, v, lo, hi, idM, idP, m, p);
    };
    auto SegN = [&](const UiRect& r, const UiRect& trk, const UiRect* bs, int n, const wchar_t* lbl, const wchar_t* const* lbs, float pos, bool dTop) {
        if (dTop) Div(r);
        tb.Add(lbl, F_BODY, { r.l + px, r.t, trk.l - 8, r.b }, CR(p.txt1), A_L);
        DrawBox(g, trk, 7.5f, p.segTrack, p.cardBorder);
        const float sw = bs[0].Width(), tl = trk.l + 2.0f + sw * pos;
        DrawBox(g, { tl, trk.t + 2, tl + sw, trk.b - 2 }, 6.0f, p.segThumb, p.segBorder);
        for (int i = 0; i < n; ++i) {
            const float d = fabsf(pos - (float)i);
            tb.Add(lbs[i], d < 0.5f ? F_CAP_SEMI : F_CAP_REG, bs[i], LerpCR(p.txt2, p.txt1, d < 1 ? 1.0f - d : 0.0f), A_C);
        }
    };

    Sec(tr.secHotkeys, lay.cardHotkey, lay.secHotkeyY);
    HkBtn(S(lay.rowHotkey), S(lay.hotkeyBtn), tr.rowUnlockHk, 1, ControlId::HotkeyBtn, HotkeyText(cfg.hotkeyMods, cfg.hotkeyVk, en), true, nullptr, ControlId::None, false);
    if (lay.showRiskyWarn) { const UiRect wr = S(lay.riskyWarnRect); DrawBox(g, wr, 6.0f, p.stBg[1]); tb.Add(tr.riskyWarn, F_SUB, { wr.l + 8, wr.t, wr.r - 8, wr.b }, CR(p.stFg[1]), A_L); }
    StepRow(S(lay.rowHold), SS(lay.stepHold), tr.rowHoldMs, cfg.holdMs, kHoldMin, kHoldMax, ControlId::StepHoldMinus, ControlId::StepHoldPlus, true);
    const UiRect tgClr = S(lay.toggleHotkeyClear);
    HkBtn(S(lay.rowToggleHotkey), S(lay.toggleHotkeyBtn), tr.rowToggleHk, 2, ControlId::ToggleHotkeyBtn, cfg.toggleHotkeyVk ? HotkeyText(cfg.toggleHotkeyMods, cfg.toggleHotkeyVk, en) : tr.notSet, cfg.toggleHotkeyVk != 0, &tgClr, ControlId::ToggleHotkeyClear, true);
    const UiRect qlClr = S(lay.quickLockHotkeyClear);
    HkBtn(S(lay.rowQuickLockHotkey), S(lay.quickLockHotkeyBtn), tr.rowQuickLockHk, 3, ControlId::QuickLockHotkeyBtn, cfg.quickLockHotkeyVk ? HotkeyText(cfg.quickLockHotkeyMods, cfg.quickLockHotkeyVk, en) : tr.notSet, cfg.quickLockHotkeyVk != 0, &qlClr, ControlId::QuickLockHotkeyClear, true);

    Sec(tr.secBehavior, lay.cardBehavior, lay.secBehaviorY);
    const UiRect thB[3] = { S(lay.themeBtns[0]), S(lay.themeBtns[1]), S(lay.themeBtns[2]) };
    const UiRect lgB[2] = { S(lay.langBtns[0]), S(lay.langBtns[1]) };
    const UiRect bdB[3] = { S(lay.boundsBtns[0]), S(lay.boundsBtns[1]), S(lay.boundsBtns[2]) };
    SegN(S(lay.rowTheme),  S(lay.themeTrack),  thB, 3, tr.rowTheme,  tr.themeSegs,  m.anim ? m.anim->themePos  : (float)(int)cfg.theme,      false);
    SegN(S(lay.rowLang),   S(lay.langTrack),   lgB, 2, tr.rowLang,   tr.langSegs,   m.anim ? m.anim->langPos   : (float)(int)cfg.lang,       true);
    SegN(S(lay.rowBounds), S(lay.boundsTrack), bdB, 3, tr.rowBounds, tr.boundsSegs, m.anim ? m.anim->boundsPos : (float)(int)cfg.boundsMode, true);

    static const ControlId kSwId[7] = {
        ControlId::SwExactMatch, ControlId::SwRemember, ControlId::SwAutoStart,
        ControlId::SwStartMin, ControlId::SwCloseToTray, ControlId::SwShowToast, ControlId::SwPlaySound
    };
    const bool swV[7] = {
        cfg.exactMatch, cfg.rememberSelection, cfg.autoStart,
        cfg.startMinimized, cfg.closeToTray, cfg.showToast, cfg.playSound
    };
    for (int i = 0; i < 7; ++i) {
        const UiRect r = S(lay.behaviorRows[i]), sw = S(lay.switches[i]); Div(r);
        if (m.hoverCtrl == kSwId[i]) DrawBox(g, { r.l + 4, r.t + 2, r.r - 4, r.b - 2 }, 8.0f, p.cardHover);
        tb.Add(tr.swLabels[i], F_BODY, { r.l + px, r.t, sw.l - 10, r.b }, CR(p.txt1), A_L);
        DrawSwitch(g, sw, m.anim ? m.anim->swPos[i + 1] : (swV[i] ? 1.0f : 0.0f), m.hoverCtrl == kSwId[i], p);
    }

    Sec(tr.secPoll, lay.cardPoll, lay.secPollY);
    StepRow(S(lay.rowPollLock), SS(lay.stepPollLock), tr.rowPollLock, cfg.pollLockedMs, kPollLockedMin, kPollLockedMax, ControlId::StepPollLockMinus, ControlId::StepPollLockPlus, false);
    StepRow(S(lay.rowPollIdle), SS(lay.stepPollIdle), tr.rowPollIdle, cfg.pollIdleMs, kPollIdleMin, kPollIdleMax, ControlId::StepPollIdleMinus, ControlId::StepPollIdlePlus, true);

    Sec(tr.rowConfigDir, lay.cardConfig, lay.secConfigY);
    {
        const UiRect pr = S(lay.rowConfigPath), br = S(lay.rowConfigBtns);
        const ConfigPathKind kind = m.cfgLoc ? m.cfgLoc->kind : ConfigPathKind::DefaultAppData;
        const wchar_t* kindStr = kind == ConfigPathKind::Portable ? tr.cfgKindPortable
                               : kind == ConfigPathKind::Custom   ? tr.cfgKindCustom
                                                                  : tr.cfgKindDefault;
        const int kindTone = kind == ConfigPathKind::Portable ? 0 : (kind == ConfigPathKind::Custom ? 1 : 3);
        const float kw = fs.MeasureDip(kindStr, F_CAP_SEMI) + 18.0f;
        const UiRect kR = { pr.r - px - kw, pr.t + 8.0f, pr.r - px, pr.b - 8.0f };
        DrawBox(g, kR, 10.0f, p.stBg[kindTone]);
        tb.Add(kindStr, F_CAP_SEMI, kR, CR(p.stFg[kindTone]), A_C);
        const std::wstring dirText = (m.cfgLoc && !m.cfgLoc->dirPath.empty()) ? m.cfgLoc->dirPath : std::wstring(L"");
        tb.Add(dirText, F_SUB, { pr.l + px, pr.t, kR.l - 10.0f, pr.b }, CR(p.txt2), A_L, true);

        Div(br);
        const bool resetDis = (kind == ConfigPathKind::DefaultAppData);
        struct CfgBtn { UiRect r; const wchar_t* s; ControlId id; bool dis; };
        for (const auto& b : { CfgBtn{ S(lay.btnConfigOpen),   tr.btnOpenDir,   ControlId::BtnConfigOpen,   false    },
                               CfgBtn{ S(lay.btnConfigChange), tr.btnChangeDir, ControlId::BtnConfigChange, false    },
                               CfgBtn{ S(lay.btnConfigReset),  tr.btnResetDir,  ControlId::BtnConfigReset,  resetDis } }) {
            const uint32_t bg = b.dis ? p.cardElev
                              : (m.pressCtrl == b.id ? p.cardPress : (m.hoverCtrl == b.id ? p.cardHover : p.cardElev));
            const uint32_t bd = b.dis ? p.cardBorder : p.secBorder;
            DrawBox(g, b.r, 8.0f, bg, bd, 1.0f, (p.isDark && !b.dis) ? p.topHi : 0);
            tb.Add(b.s, F_BTN_REG, b.r, CR(b.dis ? p.txt3 : p.txt1), A_C);
        }
    }
    DrawScrollBar(g, lay.winW - 2.5f, lay.settingsViewport, lay.settingsContentH, sc, p);
    tb.ClearClip();
    g.Restore(clip);
}

void BlitSlideAlpha(HDC dst, int w, int y, int h, HDC src, int dx, float alpha) {
    const BYTE a = (BYTE)(Clamp01(alpha) * 255.0f + 0.5f);
    if (!a || w <= 0 || h <= 0) return;
    const int sx = dx < 0 ? -dx : 0, tx = dx > 0 ? dx : 0, cw = w - (dx < 0 ? -dx : dx);
    if (cw <= 0) return;
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, a, 0 };
    GdiAlphaBlend(dst, tx, y, cw, h, src, sx, y, cw, h, bf);
}
} // namespace

bool UiRenderer::DibSurface::Ensure(HWND hwnd, int pxW, int pxH) {
    if (pxW <= 0 || pxH <= 0) return false;
    if (dc && bmp && w == pxW && h == pxH) return true;
    Release();
    HDC scr = GetDC(hwnd); if (!scr) return false;
    dc = CreateCompatibleDC(scr);
    BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), pxW, -pxH, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    if (dc) bmp = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(hwnd, scr);
    if (!bmp) { if (dc) DeleteDC(dc); dc = nullptr; return false; }
    old = SelectObject(dc, bmp); w = pxW; h = pxH; return true;
}

void UiRenderer::DibSurface::Release() {
    if (dc && old) { SelectObject(dc, old); old = nullptr; }
    if (bmp) { DeleteObject(bmp); bmp = nullptr; }
    if (dc)  { DeleteDC(dc); dc = nullptr; }
    w = h = 0;
}

UiRenderer::~UiRenderer() { Shutdown(false); }

UiRect UiRenderer::HeroQuickLockPillRect(const UiLayout& lay, bool quickLockActive, bool english) {
    const float txR = lay.masterSwitch.l - 12.0f;
    const float minL = lay.heroIcon.r + 12.0f + 98.0f;
    const float wantW = quickLockActive ? (english ? 108.0f : 86.0f) : (english ? 124.0f : 112.0f);
    const float maxW = txR - minL;
    if (maxW < 54.0f) return {};
    const float w = wantW < maxW ? wantW : maxW;
    return { txR - w, lay.heroCard.t + 9.0f, txR, lay.heroCard.t + 29.0f };
}

void UiRenderer::ApplyWin11Chrome(HWND hwnd, bool darkMode) {
    HMODULE dwm = hwnd ? LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) : nullptr;
    if (!dwm) return;
    if (FARPROC raw = GetProcAddress(dwm, "DwmSetWindowAttribute")) {
        typedef HRESULT (WINAPI *PFN)(HWND, DWORD, LPCVOID, DWORD);
        PFN fn = nullptr; memcpy(&fn, &raw, sizeof(fn));
        const theme::Palette& p = theme::GetPalette(darkMode);
        BOOL dk = darkMode ? TRUE : FALSE; DWORD rd = 2;
        COLORREF bd = theme::ToColorRef(p.cardBorder), cp = theme::ToColorRef(p.canvas), tx = theme::ToColorRef(p.txt1);
        fn(hwnd, 20, &dk, sizeof(dk)); fn(hwnd, 33, &rd, sizeof(rd));
        fn(hwnd, 34, &bd, sizeof(bd)); fn(hwnd, 35, &cp, sizeof(cp)); fn(hwnd, 36, &tx, sizeof(tx));
    }
    FreeLibrary(dwm);
}

bool UiRenderer::EnsureReady(HWND hwnd, float dpi) {
    hwnd_ = hwnd; if (dpi > 0) dpi_ = dpi;
    if (!gdipToken_) { GdiplusStartupInput in; if (GdiplusStartup(&gdipToken_, &in, nullptr) != Ok) { gdipToken_ = 0; return false; } }
    if (!fonts_ || fonts_->dpi != dpi_ || fonts_->english != surfEn_) {
        delete fonts_; fonts_ = new CachedFonts(dpi_, surfEn_);
    }
    return true;
}

void UiRenderer::PaintTab(DibSurface& dst, int tabIdx, float scale, const RenderModel& m) {
    const theme::Palette& pal = theme::GetPalette(m.darkMode);
    TextBatch tb;
    {
        Graphics g(dst.dc); SetupG(g, scale); g.Clear(C(pal.canvas));
        if (tabIdx == 0) DrawLockBody(g, tb, *fonts_, m, pal); else DrawSettingsBody(g, tb, *fonts_, m, pal);
    }
    tb.Flush(dst.dc, *fonts_, scale);
}

bool UiRenderer::PrepareFrame(HWND hwnd, const RenderModel& m, int& pxW, int& pxH) {
    if (!hwnd || !m.layout || !m.cfg || !m.guidance) return false;
    const bool en = m.cfg->lang == LangMode::EnUS;
    if (surfDark_ != m.darkMode || surfEn_ != en) { InvalidateAll(); surfDark_ = m.darkMode; surfEn_ = en; }
    if (!EnsureReady(hwnd, dpi_)) return false;
    RECT cr = {}; GetClientRect(hwnd, &cr);
    pxW = cr.right - cr.left; pxH = cr.bottom - cr.top;
    return pxW > 0 && pxH > 0;
}

/* 空闲预热：一次性预分配并预绘未激活页，点击设置首帧直接 0ms 指针交换 + 硬件混合 */
void UiRenderer::PreWarm(HWND hwnd, const RenderModel& m) {
    int pxW = 0, pxH = 0;
    if (!PrepareFrame(hwnd, m, pxW, pxH)) return;
    const int other = m.tab == ActiveTab::Lock ? 1 : 0;
    surf_[1 - other].Ensure(hwnd, pxW, pxH);
    if (!snapValid_[other] || surf_[other].w != pxW || surf_[other].h != pxH) {
        if (surf_[other].Ensure(hwnd, pxW, pxH)) { PaintTab(surf_[other], other, dpi_ / 96.0f, m); snapValid_[other] = true; }
    }
}

void UiRenderer::Shutdown(bool unloadGdipDll) {
    for (auto& s : surf_) s.Release();
    InvalidateAll(); delete fonts_; fonts_ = nullptr;
    if (gdipToken_) { GdiplusShutdown(gdipToken_); gdipToken_ = 0; }
    if (unloadGdipDll) __FUnloadDelayLoadedDLL2("gdiplus.dll");
}

void UiRenderer::Resize(int pxW, int pxH) {
    surf_[0].Release(); surf_[1].Release(); InvalidateAll();
    if (gdipToken_ && pxW > 0 && pxH > 0) surf_[2].Ensure(hwnd_, pxW, pxH);
}

void UiRenderer::SetDpi(float dpi) { if (dpi > 0) { dpi_ = dpi; surf_[0].Release(); surf_[1].Release(); InvalidateAll(); } }

void UiRenderer::Render(HWND hwnd, HDC targetDc, const RenderModel& m) {
    int pxW = 0, pxH = 0;
    if (!targetDc || !PrepareFrame(hwnd, m, pxW, pxH) || !surf_[2].Ensure(hwnd, pxW, pxH)) return;

    const theme::Palette& pal = theme::GetPalette(m.darkMode);
    const float scale = dpi_ / 96.0f;
    const float tabPos = m.anim ? m.anim->tabPos : (m.tab == ActiveTab::Settings ? 1.0f : 0.0f);
    const bool inTrans = tabPos > 0.002f && tabPos < 0.998f;

    if (!inTrans) {
        const int cur = tabPos <= 0.5f ? 0 : 1;
        TextBatch tb;
        {
            Graphics g(surf_[2].dc); SetupG(g, scale); g.Clear(C(pal.canvas));
            DrawTopBar(g, tb, m, pal);
            if (cur == 0) DrawLockBody(g, tb, *fonts_, m, pal); else DrawSettingsBody(g, tb, *fonts_, m, pal);
            if (m.showFocusRing && m.focusCtrl != ControlId::None && m.focusCtrl != ControlId::ProcList) {
                float rad = kBtnRadius; const UiRect fr = ControlFocusRect(*m.layout, m.focusCtrl, m.settingsScrollY, rad);
                if (fr.Width() > 0 && fr.Height() > 0) {
                    GraphicsState st = g.Save();
                    if (cur == 1 && m.focusCtrl != ControlId::TabLock && m.focusCtrl != ControlId::TabSettings)
                        g.SetClip(RectF(m.layout->settingsViewport.l, m.layout->settingsViewport.t, m.layout->settingsViewport.Width(), m.layout->settingsViewport.Height()));
                    DrawBox(g, { fr.l - 2, fr.t - 2, fr.r + 2, fr.b + 2 }, rad + 2, 0, pal.focus, 2.0f); g.Restore(st);
                }
            }
        }
        tb.Flush(surf_[2].dc, *fonts_, scale);
        backValid_ = true; backTab_ = cur; snapValid_[cur] = false;
    } else {
        if (backValid_ && surf_[2].w == pxW && surf_[2].h == pxH) {
            std::swap(surf_[2], surf_[backTab_]); snapValid_[backTab_] = true; backValid_ = false;
            if (!surf_[2].Ensure(hwnd, pxW, pxH)) return;
        }
        for (int i = 0; i < 2; ++i) {
            if (!snapValid_[i] || surf_[i].w != pxW || surf_[i].h != pxH) {
                if (surf_[i].Ensure(hwnd, pxW, pxH)) { PaintTab(surf_[i], i, scale, m); snapValid_[i] = true; }
            }
        }
        const int bodyY = (int)(44.0f * scale + 0.5f), bodyH = pxH - bodyY;
        SetDCBrushColor(surf_[2].dc, theme::ToColorRef(pal.canvas));
        RECT full = { 0, 0, pxW, pxH }; FillRect(surf_[2].dc, &full, (HBRUSH)GetStockObject(DC_BRUSH));
        const float p = Clamp01(tabPos), slide = 28.0f * scale;
        if (snapValid_[0]) BlitSlideAlpha(surf_[2].dc, pxW, bodyY, bodyH, surf_[0].dc, (int)floorf(-slide * p + 0.5f), 1.0f - p);
        if (snapValid_[1]) BlitSlideAlpha(surf_[2].dc, pxW, bodyY, bodyH, surf_[1].dc, (int)floorf( slide * (1.0f - p) + 0.5f), p);
        TextBatch tb;
        {
            Graphics g(surf_[2].dc); SetupG(g, scale);
            g.SetClip(RectF(0, 0, (float)pxW / scale, 44.0f)); DrawTopBar(g, tb, m, pal);
        }
        tb.Flush(surf_[2].dc, *fonts_, scale);
    }
    BitBlt(targetDc, 0, 0, pxW, pxH, surf_[2].dc, 0, 0, SRCCOPY);
}
