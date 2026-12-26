# CursorLock

[![Build](https://github.com/Skyish1/CursorLock/actions/workflows/build.yml/badge.svg)](https://github.com/Skyish1/CursorLock/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

**English** | **[简体中文](#简体中文)**

A lightweight, dependency-free Windows utility that keeps your mouse cursor locked inside windowed or borderless fullscreen apps and games on multi-monitor setups.

## Features

- **Zero dependencies** — Single standalone C++17 Win32 binary (~429 KB), no .NET or VC++ runtime required.
- **No process injection** — Pure user-mode using standard Win32 APIs (`ClipCursor`, out-of-context `SetWinEventHook`, `CreateToolhelp32Snapshot`); no DLL injection, no memory access, no global input hooks, no input simulation.
- **0 Hz event-driven idle** — Zero timer wakeups when targets are unfocused, with automatic recovery after UAC or `Win+L`.
- **Smart unlock & Quick-Lock** — Tap your hotkey for momentary release or hold to stay unlocked until clicking back; supports mouse side buttons, global toggle hotkey, and Quick-Lock for any window or monitor.
- **Clean configuration** — Saves `CursorLock.ini` to `%APPDATA%\CursorLock\` by default (no stray files on Desktop/Downloads), auto-enables portable mode if `CursorLock.ini` exists beside the `.exe`, and supports custom folders in Settings.
- **Native UI** — Dark / Light / System themes, English / Simplified Chinese switching, Per-Monitor DPI v2, configurable lock bounds (`VisibleFrame` / `WholeWindow` / `ClientArea`), and tray status feedback.

## Quick Start

1. Download `CursorLock.exe` from [Releases](https://github.com/Skyish1/CursorLock/releases) and run it directly — no installation required.
2. Select target apps from the running list (or add an `.exe` manually).
3. Minimize to tray; the cursor locks automatically whenever a selected app is in the foreground.

## Build & Test

Requires Visual Studio 2019+ with the **Desktop development with C++** workload:

```bat
git clone https://github.com/Skyish1/CursorLock.git
cd CursorLock
build.bat                                   # Build CursorLock.exe (/std:c++17 /W4 /WX)
test.bat                                    # Run unit & property tests (835 assertions)
python tools/check_iat.py CursorLock.exe    # Verify clean Win32 import table
```

## Security

CursorLock **never injects into game processes**, never opens target process handles (`OpenProcess`), never reads or writes memory, and never installs global input hooks or simulates mouse/keyboard input. All imports can be audited directly via `tools/check_iat.py` or `dumpbin /imports CursorLock.exe`.

> Note: Third-party security and anti-cheat policies are outside our control and may change at any time. Use at your own discretion.

## License

[MIT](LICENSE)

---

## 简体中文

**CursorLock** 是一款轻量、零依赖的 Windows 多屏鼠标锁定工具，在窗口化或无边框全屏游戏处于前台时自动将光标限制在目标窗口内，避免移动鼠标时误点到副屏。

### 核心特性

- **单文件零依赖** — 纯 C++17 原生 Win32 实现（约 429 KB），静态链接 CRT，无需安装 .NET 或 VC++ 运行库。
- **不注入游戏进程** — 纯用户态调用公开标准 Win32 API（`ClipCursor`、`WINEVENT_OUTOFCONTEXT` 前台事件、`CreateToolhelp32Snapshot`）；无 DLL 注入、无进程句柄打开、无内存读写、无全局键鼠钩子、无输入模拟。
- **0 Hz 事件驱动待机** — 目标不在前台时彻底停表休眠（零唤醒），支持 UAC 或 `Win+L` 锁屏返回后自动恢复锁定。
- **智能解锁与快速锁定** — 短按热键瞬时放开、长按保持解锁直至点回窗口；支持鼠标侧键、全局启停热键，以及针对当前窗口或屏幕的一键「快速锁定」。
- **干净的配置管理** — 默认将配置存于 `%APPDATA%\CursorLock\CursorLock.ini`，放桌面或下载目录运行不产生散落文件；同目录已有 `CursorLock.ini` 时自动兼容便携模式，也可在设置页查看、打开或自定义配置目录。
- **原生界面体验** — 深色 / 浅色 / 跟随系统三档主题、中英双语实时切换、多屏 Per-Monitor DPI v2 自适应、三档锁定边界（可见窗 / 整窗 / 客户区）及常驻托盘状态指示。

### 快速开始

1. 前往 [Releases](https://github.com/Skyish1/CursorLock/releases) 下载 `CursorLock.exe`，放到任意目录双击运行（免安装）。
2. 在运行中列表勾选需要锁定的程序（或手动添加 `.exe`）。
3. 最小化到系统托盘即可；当所选程序切到前台时自动生效，切出或按热键立即释放。

### 自行编译与测试

需要 Visual Studio 2019 或更高版本（勾选「使用 C++ 的桌面开发」）：

```bat
git clone https://github.com/Skyish1/CursorLock.git
cd CursorLock
build.bat                                   # 编译 CursorLock.exe（/std:c++17 /W4 /WX）
test.bat                                    # 运行单元测试与性质验证（835 条断言）
python tools/check_iat.py CursorLock.exe    # 校验 PE 导入表与动态解析
```

### 安全说明

CursorLock **不注入任何游戏进程**，不调用 `OpenProcess` 打开目标进程句柄，不读写内存，不挂载全局键鼠钩子，也不模拟任何键鼠输入。编译后可直接运行 `tools/check_iat.py` 或 `dumpbin /imports CursorLock.exe` 核验全部系统调用。

> 提示：第三方安全软件或反作弊机制的判定策略不受本工具控制，任何外部工具都无法提供 100% 绝对担保，请结合自身场景自行评估使用。

### 开源协议

[MIT](LICENSE)
