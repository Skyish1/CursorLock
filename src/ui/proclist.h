/* CursorLock - ui/proclist.h | 零 OpenProcess 进程识别 + PID 复用防护 + DWM 可见外框 + 32-bit 图标 */
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>
#include <string>
#include <unordered_map>
#include <vector>

struct ProcIconPixels { int width = 0, height = 0; std::vector<uint32_t> bgra; };
struct ProcEntry      { std::wstring name, title; ProcIconPixels icon; bool running = true; };
struct PidNameCache   { std::unordered_map<DWORD, std::wstring> pidToName; std::unordered_map<HWND, DWORD> hwndToPid; DWORD lastRefreshTick = 0; uint32_t refreshSeq = 0; };

void           BuildPidNameMap(PidNameCache& cache, DWORD nowTick);
std::wstring   LookupForegroundProcessName(HWND fg, DWORD pid, DWORD nowTick, PidNameCache& cache);
bool           QueryVisibleWindowBounds(HWND hwnd, RECT& outRect);
bool           IsWindowCloaked(HWND hwnd);
bool           IsDesktopOrShellWindow(HWND hwnd);
void           UnloadDwmApi();
ProcIconPixels MakePlaceholderIconPixels(int cx, int cy, bool runningFallback = false);
void           ScanProcesses(int iconCx, int iconCy, std::vector<ProcEntry>& out, PidNameCache& pidCache);
