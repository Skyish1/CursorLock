# 更新日志 · Changelog

本仓库采用 [Keep a Changelog](https://keepachangelog.com/) 风格，版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

## [2.0.0] - 2026-12-26

### 重构、性能跃升与反作弊合规升级

- **全窗口延迟加载 GDI+ 矢量 + 原生 ClearType + Win11 DWM 视觉重构**：保持纯 C++17 `/MT` 零依赖单 exe（~429 KB，438,784 B），采用 Apple × Linear / Raycast 风格（深色默认 / 浅色 / 跟随系统三档主题 + WCAG AA ≥ 4.5:1 语义色板 + 严格 Apple $G^2$ 连续曲率圆角 + Win11 原生圆角与 DWM 标题栏融合；延迟加载 `/DELAYLOAD:gdiplus.dll /DELAY:UNLOAD`，托盘休眠时彻底卸载 `gdiplus.dll` / `winmm.dll` 将工作集压至约 `0.40 MB`）。
- **单窗口「锁定 | 设置」分段切换 + 实时双语 + 即时生效**：顶部居中 macOS 胶囊分段控件无缝切换两视图，支持简体中文 / English 实时双语、目标搜索过滤（`Ctrl+F`）与已选置顶，所有设置即时生效并采用 `.tmp` + `MoveFileExW` 原子落盘；支持垂直拉伸、`Ctrl+,` 快捷键与完整 `Tab` / `↑↓` / `Space` / `Enter` 键盘无障碍操作。
- **顶部 Live Lock Status Hero Card + 状态反馈**：状态徽章胶囊 + 去重副文案 + 大号 Apple 主开关 + 溢出安全键帽热键回显置顶，配备轻量 Toast 浮窗与按需加载提示音；支持托盘与 Hero 卡片快捷启停「快速锁定」。
- **苹果风步进器替代旧式文本输入框**：长按阈值（支持 `1–3000 ms` 十位对齐平滑步进）、重锁校验间隔、待机兜底轮询升级为矢量步进器（支持点击、`Shift` 快速步进、左手鼠标兼容的长按连发与延迟落盘、鼠标滚轮微调）。
- **事件驱动 0Hz 待机 + UAC/`Win+L` 恢复 + 零拷贝热路径 + `GetClipCursor` 脏检查**：引入 `SetWinEventHook`（监听 `EVENT_SYSTEM_FOREGROUND` 与 `EVENT_SYSTEM_DESKTOPSWITCH`，`WINEVENT_OUTOFCONTEXT`），待机/停用态彻底停表（**0 次/秒唤醒**）且安全桌面返回后自动恢复；热路径采用零堆分配 `EvaluateRef` + 窗口矩形/DWM 边界缓存与 `GetClipCursor` 脏检查，避免高频冗余系统调用。
- **极致零 `OpenProcess` 反作弊合规 + CI 自动 IAT 门禁**：彻底移除主程序中的所有 `OpenProcess` 与 `QueryFullProcessImageNameW` 调用，改用公开文档化的 `CreateToolhelp32Snapshot` PID 缓存（含 PID 复用防护）+ `WM_GETICON` 图标获取（同时跳过自身进程与 Win11 Cloaked 幽灵 UWP 窗）；新增零依赖 `tools/check_iat.py` 接入 GitHub Actions CI，自动校验 PE 静态/延迟导入表及源码 `GetProcAddress` 动态解析。
- **数据驱动精简重构与分层归位**：将 `ui_state.h/.cpp` 归位至纯逻辑层 `src/core/`（剥离 `<windows.h>` 依赖），移除旧 `widgets.h/.cpp` 与旧版 `LockCursor.ps1` / `Start-LockCursor.bat` 遗留脚本；将 `config_io.cpp` 纳入 `test.bat` 单元测试，测试套件覆盖 **835 条断言** + **14,000+ 次随机性质不变量试探**。

### 新增

- **三档锁定边界（`LockBounds`）**：默认 `VisibleFrame`（`DWMWA_EXTENDED_FRAME_BOUNDS` 剔除 Win10/11 约 7px 不可见透明阴影），可选 `WholeWindow` / `ClientArea`，向下兼容旧版 `LockWholeWindow=0/1`。
- **全局无钩子热键与一键快速锁定**：新增 `RegisterHotKey` 全局启停总开关与「快速锁定」（支持当前窗口及其附属弹窗自动暂停/恢复，或当前屏幕锁定；托盘右键菜单与主界面 Hero 卡片均提供快捷入口）。
- **「关闭时最小化到托盘」可选**（`CloseToTray`，默认 `1`）：启动即常驻系统托盘，点主窗口右上角关闭按钮（含 Alt+F4、任务栏右键关闭）隐藏到托盘后台继续锁定；真正退出走托盘右键「退出」。
- **默认 `%APPDATA%\CursorLock\CursorLock.ini` + 便携模式兼容 + 自定义配置目录**：新安装默认将配置存至 `%APPDATA%\CursorLock\CursorLock.ini`，直接放在桌面或下载目录运行不留散落文件；exe 同目录已存在可写 `CursorLock.ini` 时自动启用便携模式（只读目录则自动迁移）；设置页新增「配置文件位置」卡片（展示默认/便携/自定义徽章与目录路径，提供「打开 / 更改… / 恢复默认」按钮，支持系统文件夹选择器、目标目录已有配置时选择载入或覆盖，以及从便携模式切出时的旧文件自动清理）。
- **多编码配置容错**：`DecodeConfigBytes` 支持 UTF-16LE/BE、UTF-8（含/不含 BOM）与系统 ANSI（GBK）回退。

### 修复

- **托盘与运行状态实时同步**：修复 `StartMinimized=1` 或最小化回托盘后 `runningNames` 停滞以及游戏退出后不更新 `Idle` ↔ `TargetNotRunning` 的问题；修复启动非最小化时托盘图标缺失（现启动即常驻）。
- **跨副本自启保护与配置边界修复**：真正落地跨副本自启路径保护（`AutoStartQueryPath` + `PlanAutoStartSync`），临时副本启动不再覆写现有正式目录的 `HKCU\...\Run\CursorLock` 注册表项或污染自身 INI；联动校验 `Explorer\StartupApproved\Run` 禁用标记；`SaveConfig` 失败时弹出 Toast 提示；移除失效冗余字段 `Settings::lockWholeWindow` 并修复非法 `LockBounds` 阻断 `LockWholeWindow` 兼容回退的问题。
- **热键校验、冲突与侧键防呆统一**：修复全局热键录制到鼠标侧键/纯修饰键时静默吞掉的问题（现弹 Toast 提示）；补齐解锁/全局启停/快速锁定三路热键冲突检测与 `RegisterHotKey` 失败回滚提示；统一 `IsRiskyHotkey` 对独立鼠标侧键（`VK_XBUTTON1`/`VK_XBUTTON2`）不误报风险警告。
- **高频热路径与进程列表细节修复**：锁定态保持 10 ms 输入边沿采样同时缓存 DWM/窗口矩形并仅在需要时调用 `WindowFromPoint`，避免无谓高频 RPC；进程列表排除 CursorLock 自身、同名多窗优先选择有图标的大窗口、包含匹配模式下已匹配的关键字行显示真实匹配进程名而非「未运行」；修复关闭提示音时过早同步 `FreeLibrary(winmm.dll)` 竞态；搜索框补齐 `Ctrl+V` 粘贴与 `Delete` / `Ctrl+Backspace`，`BtnAddFile` 放宽路径缓冲至 4096 字符并修正 `nFilterIndex=1`。
- **托盘/自绘 Alpha 契约、DLL 预加载与交互边界修复**：修正 `CreateAppIcon()` 与 `proclist.cpp` Alpha 预乘、`dwmapi.dll`/`winmm.dll` 强制 `LOAD_LIBRARY_SEARCH_SYSTEM32`、热键录制初始键隔离与系统菜单屏蔽、`CS_DBLCLKS` 步进器连点吞噬、`ParseUInt` 整数溢出回绕、`AdjustWindowRectExForDpi` 跨屏尺寸偏移与 `WM_ENDSESSION` 光标释放。

## [1.0.0] - 2026-10-13

首个公开版本。

### 功能

- **客户区矩形锁定**：锁定目标窗口的**客户区**（可见画面，不含 Win10/11 不可见阴影边框），而非整个窗口矩形。
- **零依赖**：纯 Win32 API + `/MT` 静态链接 CRT，单 exe，无需 .NET / VC++ 运行库。
- **不注入游戏进程**：仅用系统 API `ClipCursor` + 只读 `OpenProcess`，反作弊不会将其识别为异常模块。
- **可自定义临时解锁热键**：支持修饰键组合、单键、**鼠标侧键（后退/前进键）**捕获。
- **解锁方式不用选，自动判别（按住时长可配置）**：
  - 点一下热键（立刻松手）→ 按住期间解开，**松手即锁回**。战斗中误按只闪一下，鼠标不会跑出去不回。
  - 按住热键超过 `HoldMs`（默认 400ms，范围 100–3000，**可在设置里改**）→ 解开并**保持解锁**；
    再按一下热键、在游戏窗口里点一下左键、或切出游戏再切回，即锁回。
- **锁定范围可选**（`LockWholeWindow`，默认 `1`）：`1` = 整个窗口矩形（含标题栏与不可见阴影边框，
  与早期 `.ps1` 版一致，光标能用到屏幕边缘、边框处更不容易与游戏自己的 `ClipCursor` 打架）；
  `0` = 仅客户区（可见画面，边界内缩约 7px，但画面外会留一圈死区）。
- **轮询间隔可配置**：`PollLockedMs`（默认 10，范围 5–100）、`PollIdleMs`（默认 120，范围 30–1000），在设置窗口直接改，超范围自动钳制。
  锁定态默认取 10ms 而不是更大值：任何一次"裁剪被外部清掉"的时间窗都以它为上限，快甩鼠标时它就是"光标能跑多远"的时间预算。
  若遇到"贴近边框光标抖动"（游戏也调 `ClipCursor` 导致两边夹击），可把该值**调大**（如 50ms）减少夹击频率。
- **最小化到托盘时裁剪工作集**（`SetProcessWorkingSetSize`），任务管理器内存占用明显下降。
- **多显示器 / 不同缩放**：声明 Per-Monitor V2 感知，跨屏拖动时按新屏 DPI 重建字体与控件
  （不再出现"框变大、内容变小"的错位）；锁定坐标恒为物理像素，与 `ClipCursor` 同坐标系。
- **界面简洁**：主界面仅一个「启用锁定」总开关，其余设置收进独立的「设置…」窗口。
- **四处防呆**：未选目标、目标未运行、热键有风险、前台优先，均在界面直接提示。
- **托盘状态反馈**：图标随状态变色（绿/灰/橙/红），悬停显示当前状态，右键菜单可一键停用。
- **单元测试**：纯逻辑层 **299 条断言**，`test.bat` 一键运行。

### 已知限制

- 鼠标驱动若把侧键映射成键盘按键，CursorLock 收到的会是键盘事件（界面可能显示为 `D`/`G` 等）；根因在鼠标驱动，需 raw HID / 拦截驱动才能彻底解决，当前不引入此类重依赖。
- 反作弊相关行为边界见 `SECURITY.md`：建议关闭开机自启，且不要与任何修改器/训练器同时运行。

