/* CursorLock - ui/toast.h | 非聚焦穿透悬浮胶囊提示 (UpdateLayeredWindow) + 动态 winmm 柔音合成 */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../core/guidance.h"
#include <windows.h>
#include <stdint.h>
#include <string>
#include <vector>

class StatusFeedback {
public:
    StatusFeedback() = default;
    ~StatusFeedback();
    StatusFeedback(const StatusFeedback&) = delete;
    StatusFeedback& operator=(const StatusFeedback&) = delete;

    void Init(HINSTANCE hInst, HWND hostHwnd, UINT_PTR audioUnloadTimerId);
    void Shutdown();
    void ReleaseDormantResources();

    void Notify(FeedbackEvent ev, const std::wstring& message, bool showToast, bool playSound,
                bool darkMode, HWND anchorHwnd, int fallbackDpi, bool english, HMONITOR anchorMon = nullptr);
    void ShowNotice(const std::wstring& message, bool isError, bool darkMode,
                    HWND anchorHwnd, int fallbackDpi, bool english);
    void HideToastNow();
    void StopAudio();
    void UnloadAudio();

private:
    enum class Tone { Ok = 0, Warn = 1, Off = 2, Neutral = 3 };
    static Tone ToneFor(FeedbackEvent ev);

    void ShowToastInternal(const std::wstring& message, Tone tone, bool darkMode,
                           HWND anchorHwnd, int fallbackDpi, bool english, HMONITOR anchorMon);

    bool EnsureToastWindow();
    bool RenderToastSurface(const std::wstring& text, Tone tone, bool darkMode, int dpi, bool english,
                            int& outW, int& outH);
    void ReleaseToastSurface();
    void UpdateToastFrame();
    static LRESULT CALLBACK ToastWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void PlayChime(FeedbackEvent ev);
    static std::vector<uint8_t> BuildChimeWav(int kind);

    HINSTANCE            hInst_              = nullptr;
    HWND                 hostHwnd_           = nullptr;
    UINT_PTR             audioUnloadTimerId_ = 0;
    bool                 classReg_           = false;
    HWND                 toastHwnd_          = nullptr;

    HDC                  dibDc_              = nullptr;
    HBITMAP              dibBmp_             = nullptr;
    HGDIOBJ              dibOld_             = nullptr;
    int                  dibW_               = 0;
    int                  dibH_               = 0;

    int                  baseX_              = 0;
    int                  baseY_              = 0;
    int                  toastDpi_           = 96;
    LARGE_INTEGER        qpcFreq_            = {};
    LARGE_INTEGER        animStartQpc_       = {};
    bool                 toastActive_        = false;

    HMODULE              hWinmm_             = nullptr;
    std::vector<uint8_t> wavBuf_;
    bool                 audioPlaying_       = false;
};
