# CursorLock · 光标锁

[![Build](https://github.com/Skyish1/CursorLock/actions/workflows/build.yml/badge.svg)](https://github.com/Skyish1/CursorLock/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows-blue)](https://en.wikipedia.org/wiki/Microsoft_Windows)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C)](https://isocpp.org/)

> CursorLock is a tiny, dependency-free Win32 utility that keeps your mouse cursor locked inside the window of a windowed / borderless game (e.g. CrossFire). It uses only `ClipCursor`, event-driven `SetWinEventHook` (0 Hz idle wakeups + UAC/`Win+L` desktop-switch recovery), and zero-`OpenProcess` `CreateToolhelp32Snapshot` process discovery — no hooks, no injection, anti-cheat friendly.

给**窗口化 / 无边框**游戏用的光标锁定小工具。

- 想一起改进？见 [CONTRIBUTING.md](CONTRIBUTING.md)；安全相关问题见 [SECURITY.md](SECURITY.md)。

## 这是什么

很多老游戏（比如穿越火线）在窗口化或无边框模式下，**Windows 不会限制光标位置**。
快速甩鼠标时，光标会冲出游戏窗口跑到副屏，游戏立刻丢失焦点——准星卡住、指针跳出来。

现代游戏会自己调用 `ClipCursor` 把光标锁在窗口里，但老引擎不做这件事。
**CursorLock 就是替它们做这件事**：你告诉它锁定哪个进程，它就在该进程位于前台时，
把光标限制在目标窗口内（**默认锁 DWM 可见外框 `VisibleFrame`**，剔除 Win10/11 约 7px 不可见透明阴影边框，也可在设置里切为整窗矩形或仅客户区）；切出去或按住热键时立刻放开。

## 特点

| | |
|---|---|
| **零依赖** | 纯 C++17 Win32 API + 延迟加载 GDI+（`/DELAYLOAD:gdiplus.dll /DELAY:UNLOAD`）+ 原生 ClearType 批量排版 + `/MT` 静态链接 CRT，单个 exe（~429 KB），不需要 .NET / VC++ 运行库 |
| **零注入 · 零 `OpenProcess`** | 全程不调用 `OpenProcess`、不向游戏进程申请任何内核句柄；仅用 `ClipCursor` + `CreateToolhelp32Snapshot` 快照，支持 `tools/check_iat.py` 与 `dumpbin /imports` 自动门禁核验 |
| **事件驱动 0Hz 待机** | 由 `SetWinEventHook` 监听 `EVENT_SYSTEM_FOREGROUND` 与 `EVENT_SYSTEM_DESKTOPSWITCH`，待机彻底停表（0 次/秒唤醒）且支持 UAC / `Win+L` 返回自动恢复；锁定态经 `GetClipCursor` 脏检查跳过冗余写入 |
| **开箱即用** | 默认已含 `crossfire`；打开就能看到运行中的程序（自动过滤自身与 Win11 隐藏 UWP 幽灵窗），带真实图标，支持 `Ctrl+F` 实时搜索、已选置顶与精确/包含匹配切换 |
| **三类热键 + 一键快速锁定** | 临时解锁热键支持修饰键组合、单键与**鼠标侧键（后退/前进键）**；额外支持无钩子 `RegisterHotKey` 全局启停总开关与「快速锁定」（锁当前窗口或当前屏幕，托盘/主界面均可快捷启停） |
| **解锁方式不用选** | 一种模式自动判别：**点按**=松手即锁回（战斗中误按只闪一下）；**长按阈值**（默认 400 ms，支持 `1–3000 ms`）=保持解锁，要去副屏待一会就这么用 |
| **Apple × Linear 单窗口界面** | 深色默认 / 浅色 / 跟随系统三档主题 + Win11 原生圆角与 DWM 标题栏融合，支持简中 / English 实时双语切换、状态 Toast 提示与轻量音效，所有设置即时生效并原子落盘 |
| **已选目标一眼可见** | 列表里同时列出"运行中"和"已选但未运行"的程序，灰色圆环区分，不会出现"选了却找不到" |
| **常驻托盘状态反馈** | 启动即常驻系统托盘，图标随状态变色（绿/灰/橙/红），悬停显示当前状态；右键菜单可一键停用或启停快速锁定 |
| **自带应用图标** | exe 内嵌 16/24/32/48/256 多尺寸图标（含 alpha），资源管理器 / 任务栏 / Alt+Tab / 标题栏一致显示 |
| **四处防呆** | 未选目标、目标未运行、热键有风险、前台优先，都会在界面上直接提示 |
| **严格单元测试 + 性质验证 + CI 门禁** | 纯逻辑层 + 配置 IO + 布局状态机 **835 条断言** + **14,000+ 次随机性质不变量试探**，`test.bat` 一键跑，CI 自动校验 IAT 反作弊红线 |
| **开源** | MIT 协议 |

> 关于体积与内存（实测）：exe **~429 KB**（`/MT` 静态链接 CRT，零外部运行库）；
> 渲染采用延迟加载 GDI+ 矢量（Apple $G^2$ 连续曲率圆角）+ 原生 ClearType 批量排版 + Win11 DWM，最小化到托盘时自动卸载 `gdiplus.dll` / `winmm.dll` 并裁剪工作集（`SetProcessWorkingSetSize`，静默托盘休眠实测约 `0.40 MB` WS），
> 待机时由 `SetWinEventHook` 事件驱动且定时器彻底停表，后台 CPU 占用趋近于 0。

## 获取与安装

### 方式一：直接下载（给使用者）

到本仓库的 **Releases** 页面下载 `CursorLock.exe`，放到任意目录，双击即可运行。

- **不需要安装**，**不需要 .NET / VC++ 运行库**（已静态链接 CRT）
- 首次运行默认将配置保存到 `%APPDATA%\CursorLock\CursorLock.ini`，即使把 exe 直接放在桌面或下载目录也不会产生散落文件；如需便携模式，在 exe 同目录放置可写的 `CursorLock.ini` 即可自动识别，也可随时在设置页更改或打开配置目录
- 想改解锁热键、长按阈值、锁定范围、主题或语言等，切到窗口顶部的「设置」标签（或按 `Ctrl+,`）

### 方式二：自己编译（给开发者）

```bash
git clone https://github.com/Skyish1/CursorLock.git
cd CursorLock
build.bat                           # 编译主程序 -> CursorLock.exe（/std:c++17 /W4 /WX）
test.bat                            # 编译并运行单元测试与性质不变量测试（835 条断言）
python tools/check_iat.py CursorLock.exe  # 校验 PE 导入表与动态解析反作弊红线
```

需要 **Visual Studio 2019 或更高版本**，安装时勾选「**使用 C++ 的桌面开发**」工作负载。
`build.bat` 用 `vswhere` 自动定位 MSVC 与 Windows SDK，**不需要手工配环境变量**。

> **仓库里不包含编译好的 exe**（已在 `.gitignore` 中排除）。
> 想拿可执行文件请走 Releases，或按上面方式二自行编译。

## 界面

采用参考 Apple × Linear / Raycast 的**单窗口分组卡片界面**（延迟加载 GDI+ $G^2$ 连续曲率矢量 + 原生 Win32 ClearType 批量排版 + Win11 原生圆角与 DWM 标题栏融合；默认深色，支持浅色 / 跟随系统与简中 / English 实时切换），顶部通过分段控件在「**锁定**」与「**设置**」之间无缝切换，所有设置改动**即时生效并原子落盘**。窗口支持**垂直拉伸**查看更多进程，支持 `Ctrl+F` 搜索过滤、`Ctrl+,` 快捷切换设置页与 `Tab` 键盘焦点导航。

**锁定视图**（默认 440×640，支持垂直拉伸）：

```
┌─ 光标锁 CursorLock ─────────────────────────── ─  ✕ ┐
│                  ┌──────────┬──────────┐             │
│                  │   锁定   │   设置   │             │
│                  └──────────┴──────────┘             │
│  ┌────────────────────────────────────────────────┐  │
│  │  (◎)  已锁定                       [ ━━━● ]   │  │
│  │       已锁定 · 前台：crossfire                 │  │
│  │  ────────────────────────────────────────────  │  │
│  │  临时解锁 [Ctrl] + [Alt] · 点按放开 / 长按400ms │  │
│  └────────────────────────────────────────────────┘  │
│                                                      │
│  目标程序                          已选 2 · 运行中 12 │
│  ┌────────────────────────────────────────────────┐  │
│  │  [✓] 🎯 crossfire      穿越火线                │  │
│  │  ────────────────────────────────────────────  │  │
│  │  [ ] 🌐 chrome         Google Chrome           │  │
│  │  ────────────────────────────────────────────  │  │
│  │  [✓] ○  cstrike        未运行                  │  │
│  └────────────────────────────────────────────────┘  │
│  [ 刷新列表 ]  [ + 添加程序文件… ]      [ 清空已选 ]  │
└──────────────────────────────────────────────────────┘
```

**设置视图**（同窗切换，即时生效）：

```
┌─ 光标锁 CursorLock ─────────────────────────── ─  ✕ ┐
│                  ┌──────────┬──────────┐             │
│                  │   锁定   │   设置   │             │
│                  └──────────┴──────────┘             │
│  解锁热键                                            │
│  ┌────────────────────────────────────────────────┐  │
│  │  临时解锁热键                  [  Ctrl + Alt ] │  │
│  │  ────────────────────────────────────────────  │  │
│  │  长按保持阈值                 [ − ] 400 ms [+] │  │
│  └────────────────────────────────────────────────┘  │
│                                                      │
│  行为与启动                                          │
│  ┌────────────────────────────────────────────────┐  │
│  │  主题外观               [ 深色 | 浅色 | 系统 ] │  │
│  │  界面语言                    [ 中文 | English ] │  │
│  │  锁定范围               [ 可见框 | 整窗 | 画面 ]│  │
│  │  精确匹配进程名                        [ ●━━ ] │  │
│  │  记住上次选择的目标                    [ ━━● ] │  │
│  │  开机自动启动                          [ ●━━ ] │  │
│  │  启动时最小化到托盘                    [ ●━━ ] │  │
│  │  关闭窗口时最小化到托盘                [ ━━● ] │  │
│  │  状态切换弹窗提示 / 轻量提示音         [ ━━● ] │  │
│  └────────────────────────────────────────────────┘  │
│                                                      │
│  检测频率 · Shift+点击或滚轮快速调节                 │
│  ┌────────────────────────────────────────────────┐  │
│  │  重锁校验间隔（越小越稳）     [ − ]  10 ms [+] │  │
│  │  待机兜底轮询（事件驱动默认0Hz）[−] 120 ms [+] │  │
│  └────────────────────────────────────────────────┘  │
│                                                      │
│  配置文件位置                               [ 默认 ] │
│  ┌────────────────────────────────────────────────┐  │
│  │  %APPDATA%\CursorLock                          │  │
│  │  [ 打开 ]   [ 更改… ]              [ 恢复默认 ] │  │
│  └────────────────────────────────────────────────┘  │
└──────────────────────────────────────────────────────┘
```

> **即时生效**：设置页内的开关、步进器与热键录制改动立刻生效并写入 `CursorLock.ini`，不再弹出二次模态窗口。
> **步进器快捷操作**：悬停在步进器上可直接滚动鼠标滚轮微调；按住 `Shift` 点击或滚轮可大步长快速调节；按住 `−` / `+` 支持长按连发。
> **按住时长**：点一下热键=松手即锁回；**按住超过这里设的毫秒数**=保持解锁（再按热键 / 在窗口里点左键 / 切出游戏再切回 才锁回）。默认 `400 ms`，范围 `1–3000 ms`（低于 `100 ms` 自动切换为 `10 ms` 细步进）。
> **锁定范围**：默认采用「可见外框（`VisibleFrame`）」，通过 `DWMWA_EXTENDED_FRAME_BOUNDS` 自动剔除 Win10/11 约 7px 不可见透明阴影边框；若部分老游戏与自绘裁剪边框冲突，可在设置中切为「整个窗口（`WholeWindow`）」或「仅客户区（`ClientArea`）」。
> **检测与重锁间隔**：正常待机时由 `SetWinEventHook` 事件驱动（**0 Hz 唤醒**）；目标在前台期间，热键/输入边沿采样固定保持 `10 ms` 级高响应，而「重锁校验间隔」（`PollLockedMs`，默认 `10 ms`，范围 `10–100 ms`）控制定时重核 `GetClipCursor` 与窗口矩形的频率；待机兜底轮询默认 `120 ms`（范围 `30–1000 ms`，仅系统事件钩子不可用时生效）。
> **配置文件位置**：默认保存于 `%APPDATA%\CursorLock\CursorLock.ini`（保持桌面/下载目录整洁）；设置页会标注当前模式（默认 / 便携 / 自定义），支持一键**打开**目录、**更改…**自定义保存路径（若目标目录已有配置可选择载入或覆盖）或**恢复默认**。

## 使用方法

### 1. 勾选要锁定的游戏

列表里有**两类行**：

| 行 | 长相 | 含义 |
|---|---|---|
| **运行中** | 正常黑字 + 真实图标 + 窗口标题 | 这个程序现在开着 |
| **未运行** | **灰色** + 灰色圆环图标 + 「（未运行）」 | 你选过它，但它现在没开 |

两类都是**可以勾选/取消的**：勾上就加入锁定目标，取消就移出。

「未运行」的行之所以也显示出来，是为了让**「已选」和列表永远一致** ——
否则你选了 crossfire、游戏又没开，列表里找不到它，就会以为设置丢了。

**列表里的程序会在已选目标启动并切到前台时自动更新**——不需要先刷新。（想立刻重扫新开的程序，点底部「**刷新列表**」即可。）

> **单点整行即可勾选/取消**，仅忽略列表行的双击（避免双击把状态来回翻两次）；
> 也支持键盘 `Tab` 切入目标列表，用 `↑` / `↓` 选行、`Space` / `Enter` 切换勾选。

### 2. 添加没在运行的程序（可选）

点底部蓝色的「**+ 添加程序文件…**」，在文件对话框里选中游戏的 `.exe`，进程名会自动加入并显示在目标卡片中（右上角同步更新「已选 N · 运行中 M」）。
想全部重来就点「清空已选」（会先弹确认框）。

> **先开工具、后开游戏也没关系。** 只要游戏切到前台，工具立刻就会认出来并开始锁定，
> 不需要你去点刷新。

### 3. 设置临时解锁热键

切到顶部的「**设置**」标签（或按 `Ctrl+,`），点一下「临时解锁热键」右侧的键帽按钮，它会显示「请按下快捷键…」，
这时按下你想要的组合键（比如 `Ctrl+Alt`、`F8`、`Ctrl+Shift+Q`、`Esc`），松开即**即时生效并写入配置**。

- 纯修饰键组合（如 `Ctrl+Alt`）、普通键（如 `F8`、`Esc`）、**鼠标侧键**（显示为「鼠标后退键 / 鼠标前进键」）都支持
- **按侧键却显示出 `D`、`G` 这类普通键名？** 说明你的鼠标把侧键**映射成了键盘按键**（免驱动鼠标常见做法），
  它发出的是键盘事件而不是侧键事件。这时仍能录制，但**务必确认那个键在游戏里不被占用** ——
  例如在 CF 里 `D` 是右移键，若把热键录成 `D`，你一按 `D` 移动光标就解锁了，工具等于失效。
  想让它显示为「鼠标后退键」，需要在鼠标官方驱动里把侧键改回"前进 / 后退"功能
- **`Esc` 也是合法键位**，可以单独用，也可以组 `Ctrl+Esc`
- **想取消这次录制，点任意位置（按钮内或外部）即可取消**，不会误触到底下的其他开关或控件；录制期间屏蔽 `Alt` 系统菜单与关闭热键，防止误弹窗
- 热键设成单个非修饰键（`Esc`、`F8`…）时，下方会出现**琥珀色提示条**——这类键在游戏里常被占用（设成鼠标侧键则视为安全，不报警）

所有设置改动均**即时生效并原子写入 `CursorLock.ini`**，无需点「确定/取消」，切回「锁定」视图立即同步显示新热键与阈值。

### 4. 开启顶部「锁定」主开关，点进游戏

## 状态颜色含义

| 颜色 | 状态 | 说明 |
|---|---|---|
| 🟢 绿 | **已锁定** | 目标在前台，光标被锁在目标窗口范围内（默认整窗，可选仅客户区），甩不出去 |
| ⚪ 灰 | **待机** | 目标在运行，但不在前台（前台是别的程序） |
| 🟠 橙 | **临时解锁 / 目标未运行** | 正按着热键光标暂时自由；或已选的目标根本没启动 |
| 🔴 红 | **已停用 / 未选目标** | 总开关没勾，或一个目标都没选 |

界面默认采用**深色主题**，可在设置中随时切换为**浅色**或**跟随系统**，并支持**简体中文 / English** 实时切换。

## 行为

| 情况 | 光标 |
|---|---|
| 游戏在前台 | 锁在游戏窗口内（**默认=DWM 可见外框 `VisibleFrame`**，可在设置改为"整个窗口"或"仅客户区"） |
| **先开工具、后开游戏** | **游戏一切到前台就自动锁定**，不需要点刷新 |
| `Alt+Tab` 切出去 | 自动解锁，副屏随便用 |
| **点一下热键**（立刻松手） | 临时解锁，**松手就锁回**。战斗中误按只闪一下，鼠标不会"跑出去不回" |
| **按住热键 ≥ 0.4 秒** | 解锁并**保持**，鼠标随便用、可以去副屏；再按一下热键、或在游戏窗口里点一下左键即锁回 |
| 切出去再切回来 | **一律自动重新锁定**（不会因为你忘了而一直解锁） |
| **抓标题栏拖动窗口**（临时解锁后） | 光标可以停在标题栏（它在客户区之外），**工具不会把你拽回来**，拖动正常；松手后恢复锁定 |
| **一键快速锁定** | 可通过全局快速锁定热键锁定当前前台窗口（其附属弹窗出现时自动暂停裁剪、切回即恢复），或通过主界面 Hero 卡片 / 托盘菜单快捷锁定当前屏幕或退出 |
| **托盘图标与最小化** | **启动即常驻系统托盘**（绿=已锁定 / 灰=待机 / 橙=临时解锁或目标未运行 / 红=已停用），最小化到托盘后自动卸载 GDI+/音频模块并裁剪工作集 |
| **想临时停用整个工具** | 右键托盘图标 → 取消「启用锁定」，或按自定义的全局启停热键，不用打开主窗口 |
| UAC / `Win+L` 返回游戏 | 通过 `EVENT_SYSTEM_DESKTOPSWITCH` 在严格 0Hz 待机下自动唤醒恢复锁定 |
| explorer.exe 重启 | 托盘图标自动重建（不会"程序还在跑但图标没了"） |

## 配置

配置默认保存在 **`%APPDATA%\CursorLock\CursorLock.ini`**（从桌面或下载目录直接运行 `CursorLock.exe` 不会在旁边散落文件），并按以下优先级自动解析：

1. **便携模式（Portable）**：若 exe 同目录已存在 `CursorLock.ini` 且目录可写，自动优先使用同目录配置（兼容 U 盘 / 绿色便携用法）；若 exe 同目录只读（如 `Program Files`），首次运行会自动将该配置迁移到 `%APPDATA%\CursorLock\CursorLock.ini`。
2. **自定义目录（Custom）**：在设置页「配置文件位置」点击「更改…」通过系统目录选择器指定任意可写文件夹（路径指针保存于 `%APPDATA%\CursorLock\config_path.txt`）。若目标目录已有 `CursorLock.ini`，会弹窗询问「载入已有配置」或「用当前配置覆盖」；从便携模式切出到其他目录时，会在新配置安全落盘后自动清理旧同目录文件，避免下次启动被便携配置遮蔽。
3. **默认目录（Default）**：其余情况默认使用 `%APPDATA%\CursorLock\CursorLock.ini`；在设置页可随时点击「打开」定位配置目录，或点击「恢复默认」切回 `%APPDATA%\CursorLock`。

文件解析支持 UTF-8（含/不含 BOM）、UTF-16LE/BE 与系统默认 ANSI（如 GBK）编码。

| 配置项 | 默认值 | 含义 |
|---|---|---|
| `Enabled` | `1` | 总开关。`0` = 停用，不再锁定任何进程 |
| `Keywords` | `crossfire` | 要锁定的目标进程名，多个用逗号分隔；进程名匹配不区分大小写 |
| `ExactMatch` | `0` | 进程名匹配模式。`0` = 包含匹配（如 `crossfire` 可匹配 `crossfire_x64`）；`1` = 仅精确匹配 |
| `HotkeyMods` | `3` | 临时解锁热键的修饰键掩码：`1`=Alt `2`=Ctrl `4`=Shift `8`=Win，`3` = Ctrl+Alt |
| `HotkeyVk` | `0` | 临时解锁热键的主键虚拟码。`0` = 纯修饰键组合；`27` = Esc；`119` = F8；`5`/`6` = 鼠标后退/前进侧键 |
| `ToggleHotkeyMods` / `ToggleHotkeyVk` | `0` / `0` | 全局启停总开关热键（需键盘主键，通过无钩子 `RegisterHotKey` 注册；`0` = 未设置） |
| `QuickLockHotkeyMods` / `QuickLockHotkeyVk` | `0` / `0` | 全局一键快速锁定热键（需键盘主键，`0` = 未设置；未设热键时也可从托盘/主界面快捷启停） |
| `RememberSelection` | `1` | 记住上次勾选的目标。`1` = 记住上次勾选（默认）；`0` = 不记住上次勾选，每次以空白目标列表启动 |
| `AutoStart` | `0` | 开机自动启动。**以 Windows 注册表与任务管理器「启动应用」状态（`HKCU\...\Run\CursorLock` + `StartupApproved\Run`）为准**；从临时副本启动时不会覆写现有正式目录的开机自启路径（仅在旧路径文件已不存在时自动修复） |
| `StartMinimized` | `0` | 启动时最小化到托盘，不弹主窗口 |
| `CloseToTray` | `1` | 点主窗口关闭按钮（含 Alt+F4）时最小化到托盘继续运行；`0` = 直接退出 |
| `ShowToast` / `PlaySound` | `1` / `1` | 状态切换轻量 Toast 弹窗与提示音开关 |
| `LockBounds` | `visible` | **锁定范围**。`visible` = DWM 可见外框（默认，剔除约 7px 透明阴影边框）；`window` = 整个窗口矩形（含阴影边框）；`client` = 仅客户区（可见画面）。见下方「锁定范围怎么选」 |
| `LockWholeWindow` | `1`（兼容键） | 旧版向后兼容键（`1` = `window`，`0` = `client`）。当未显式提供合法 `LockBounds` 时自动生效；保存时同步由 `LockBounds` 派生写出 |
| `HoldMs` | `400` | **按住多久算「长按保持解锁」**（毫秒）。合法范围 `1`–`3000`，超范围自动钳到边界 |
| `PollLockedMs` | `10` | **重锁校验间隔**（毫秒，合法范围 `10`–`100`）。控制锁定态定时重核 `GetClipCursor` 与窗口矩形的频率，**越小越不容易被外部清掉后"甩出去"**；同时活动态热键/输入边沿采样保持 `10 ms` 级高响应 |
| `PollIdleMs` | `120` | 待机兜底轮询间隔（毫秒），合法范围 `30`–`1000`。正常情况下由 `SetWinEventHook` 事件驱动（待机 0 Hz 唤醒），仅事件钩子不可用时作为兜底 |
| `Theme` | `dark` | 界面主题：`dark`（深色，默认）/ `light`（浅色）/ `system`（跟随系统） |
| `Language` | `zh` | 界面语言：`zh`（简体中文）/ `en`（English）；首次无配置时按系统 UI 语言自动选择 |

示例：

```ini
; CursorLock 配置
Enabled=1
Keywords=crossfire
HotkeyMods=3
HotkeyVk=0
ToggleHotkeyMods=0
ToggleHotkeyVk=0
QuickLockHotkeyMods=0
QuickLockHotkeyVk=0
ExactMatch=0
RememberSelection=1
AutoStart=0
StartMinimized=0
CloseToTray=1
ShowToast=1
PlaySound=1
LockWholeWindow=1
LockBounds=visible
HoldMs=400
PollLockedMs=10
PollIdleMs=120
Theme=dark
Language=zh
```

> 容错：无法解析的行、未知的键、`[段名]` 行都会被忽略；字段缺失或非法时回退到默认值；
> `Keywords=` 显式写空表示"确实一个都不选"，会被尊重。旧版带 `[General]` 段头的配置也能直接读。

## 项目结构

```
CursorLock/
├─ src/
│  ├─ core/               纯逻辑层（不碰任何窗口，可单测）
│  │  ├─ keyword.h/.cpp   关键字匹配（精确/包含）、列表合并
│  │  ├─ hotkey.h/.cpp    热键状态机（含初始键隔离）、三路冲突检测、解锁状态机
│  │  ├─ settings.h/.cpp  配置结构、越界/溢出容错解析与序列化（含 LockBounds 兼容）
│  │  ├─ guidance.h/.cpp  引导状态机（零拷贝 `EvaluateRef`）与反馈事件分类
│  │  ├─ i18n.h           零分配简体中文 / English 双语词表
│  │  ├─ lockpolicy.h     光标裁剪策略（避免 ClipCursor 拽动拖动中的窗口）
│  │  ├─ ui_state.h/.cpp  纯逻辑布局几何、Apple G2 曲率、命中测试、步进器与焦点序
│  │  └─ text.h           文本工具（Trim / ToLower 等）
│  └─ ui/                 界面与系统集成层（纯 Win32 + 延迟加载 GDI+）
│     ├─ theme.h          Apple × Linear 深/浅双主题语义色板（WCAG AA 达标）
│     ├─ renderer.h/.cpp  延迟加载 GDI+ 矢量 + 原生 ClearType 批量排版与 Win11 DWM 融合
│     ├─ toast.h/.cpp     轻量状态切换 Toast 浮窗与按需加载提示音
│     ├─ tray.h/.cpp      常驻系统托盘、右键菜单与矢量准星图标生成
│     ├─ config_io.h/.cpp 多编码容错 INI 原子读写、默认 %APPDATA% / 便携 / 自定义目录切换与安全自启同步
│     ├─ proclist.h/.cpp  零 OpenProcess 进程快照（含 PID 复用防护与 Cloaked 过滤）
│     └─ mainwindow.cpp   单窗口外壳、0Hz 事件驱动前台/桌面切换监听、脏检查调度与 wWinMain
├─ tests/
│  └─ tests.cpp           控制台单元测试 + 性质不变量测试（835 条断言，14,000+ 次试探）
├─ tools/
│  ├─ check_iat.py        零依赖 PE 导入表与源码 GetProcAddress 反作弊红线门禁脚本
│  └─ make_icon.py        图标生成器（重画 CursorLock.ico，无第三方依赖）
├─ DESIGN.md               界面设计规范（Apple × Linear 视觉体系）
├─ CursorLock.ico          应用图标，16/24/32/48/256 带 alpha（tools/make_icon.py 生成）
├─ CursorLock.rc          资源脚本：应用图标（IDI_APPICON）+ 版本信息
├─ resource.h             资源 ID
├─ CursorLock.manifest    清单（PMv2 DPI 感知等）
├─ build.bat              编译主程序（含 rc 资源与 /DELAYLOAD:gdiplus.dll /DELAY:UNLOAD）
├─ test.bat               编译并运行单元测试
├─ .gitignore             排除编译产物与本地配置
├─ CONTRIBUTING.md        贡献指南
├─ SECURITY.md            安全策略 / 漏洞上报
├─ CODE_OF_CONDUCT.md     行为准则
├─ CHANGELOG.md           更新日志
├─ README.md
└─ LICENSE
```

> `docs/` 里是开发过程文档：设计文档记录了**每条决策的理由**（包括被推翻的），
> 实施计划是逐步的 TDD 清单。它们不参与编译，想了解"为什么这么写"可以看它们；
> 其中的测试数量与行号是**历史快照**，以 `test.bat` 的实测结果为准。

**为什么要分 core / ui 两层**：所有容易出错的判断逻辑（关键字匹配、勾选状态合并、
热键状态机、引导状态推导）都放在 `src/core/` 里，**完全不依赖窗口或消息循环**。
这样它们能被单元测试完整覆盖——事实上，正是这套测试在开发过程中抓出了热键状态机的
两个真 bug（见下）。`src/ui/` 只负责"把 core 算出来的结果画出来、把用户操作转成输入"。

## 编译

需要 **Visual Studio**（勾选「使用 C++ 的桌面开发」工作负载，含 C++ 工具链）。

```bat
build.bat    :: 编译主程序 -> CursorLock.exe
test.bat     :: 编译并运行单元测试 -> CursorLockTests.exe
```

两个脚本都会用 `vswhere` 自动定位 VS 并调用 `vcvars64.bat`，不需要手动开开发者命令行。

手工编译（在 VS 开发者命令行里）：

```bat
rc /nologo /fo CursorLock.res CursorLock.rc

cl /nologo /std:c++17 /utf-8 /DUNICODE /D_UNICODE /EHsc /O2 /MT /W4 /WX ^
   CursorLock.res ^
   src\ui\mainwindow.cpp src\ui\renderer.cpp src\ui\proclist.cpp ^
   src\ui\tray.cpp src\ui\config_io.cpp src\ui\toast.cpp ^
   src\core\keyword.cpp src\core\hotkey.cpp src\core\settings.cpp ^
   src\core\guidance.cpp src\core\ui_state.cpp ^
   /link /SUBSYSTEM:WINDOWS /DELAYLOAD:gdiplus.dll /DELAY:UNLOAD ^
   /MANIFEST:EMBED /MANIFESTINPUT:CursorLock.manifest /OUT:CursorLock.exe

cl /nologo /utf-8 /std:c++17 /DUNICODE /D_UNICODE /EHsc /O2 /MT /W4 /WX ^
   tests\tests.cpp src\ui\config_io.cpp ^
   src\core\keyword.cpp src\core\hotkey.cpp src\core\settings.cpp ^
   src\core\guidance.cpp src\core\ui_state.cpp ^
   /link /SUBSYSTEM:CONSOLE /OUT:CursorLockTests.exe
```

> `CursorLock.rc` 把图标（`CursorLock.ico`，即 exe 的文件/任务栏/标题栏图标）和版本信息
> 一起编进 `CursorLock.res`。必须**先用 `rc.exe` 编资源再交给 `cl`**（`cl` 不处理 `.rc`）。
> 只重编源码不会更新图标——图标是资源，`.res` 得重新生成。

静态链接仅 7 个基础 Windows 系统 DLL：`user32` / `gdi32` / `comdlg32` / `ole32` / `shell32` / `advapi32` / `kernel32`；`gdiplus.dll` 通过 `/DELAYLOAD:gdiplus.dll /DELAY:UNLOAD` 延迟加载并在托盘休眠时卸载，`dwmapi.dll` 与 `winmm.dll` 按 `LOAD_LIBRARY_SEARCH_SYSTEM32` 按需加载。`/W4 /WX` 表示四级警告并视警告为错误——本项目零警告通过。

## 实现要点

### 锁定逻辑

```cpp
HWND fg = GetForegroundWindow();   // 取前台窗口
GetClientRect(fg, &rect);          // 取客户区（可见画面，不含阴影边框）
ClientToScreen(fg, &tl);           // 左上(0,0) 转屏幕坐标
ClientToScreen(fg, &br);           // 右下(w,h) 转屏幕坐标
ClipCursor(&rect);                 // 把光标限制在可见画面内
```

### 锁定范围怎么选（`LockBounds`）

| | 可见外框 `visible`（默认） | 整个窗口 `window` | 仅客户区 `client` |
|---|---|---|---|
| 边界 | `DWMWA_EXTENDED_FRAME_BOUNDS`（剔除 Win10/11 约 7px 不可见透明阴影边框） | `GetWindowRect` 窗口外沿，含标题栏与不可见阴影边框 | `GetClientRect` + `ClientToScreen` 仅可见画面区域 |
| 优点 | 紧贴真实可见窗口边界，不滑进透明阴影且保留标题栏区域，适合绝大多数无边框/窗口化游戏 | ① 光标可贴到屏幕极边缘；② 极少数自己也调用 `ClipCursor` 的老游戏在边框处更不易与本工具互相夹击 | 严格限制在游戏绘制画面内 |
| 缺点 | 极少数自绘 `ClipCursor` 与 DWM 外框不一致的老游戏可能出现贴边抖动（可切到 `window`） | 光标可滑进一圈不可见阴影边框 | 画面边缘外有死区；若游戏也调 `ClipCursor` 容易在边框处互相夹击抖动 |

> 为什么"两边打架会抖"：`ClipCursor` 是**全局唯一**资源，任何进程都能覆盖。
> 若游戏每帧都设自己的裁剪矩形、而我们的矩形与它不同，两边就轮流生效；
> 光标被系统在"两个边界"之间反复夹/放 → 肉眼看到的就是抖动。
> 矩形越接近，来回位移越小；**把 `PollLockedMs`（重锁校验间隔）调小**能让"我们的矩形被覆盖"
> 的那段空隙更短，从而减轻抖动。若某款老游戏在默认的 `visible` 模式下贴边抖动，可在设置里切为 `window`（整窗矩形）。

### 为什么"按住鼠标键且光标在窗口非客户区"时要跳过这一轮裁剪

`ClipCursor` 有一个容易忽略的行为：**如果光标当前落在传入矩形之外，系统会立刻把光标拽进矩形**。
平时不会触发（游戏时光标本就在锁定范围内），但有一个场景会出大事：

1. 临时解锁后，把光标移到**锁定范围之外**（例如"仅客户区"模式下的标题栏）；
2. 按住左键开始拖动窗口；
3. 此时解锁结束，我们重新贴矩形 → 光标被拽回范围内；
4. Windows 的窗口拖动循环**跟着被拽动的光标走** → 窗口自己乱跑。

所以策略是（见 `src/core/lockpolicy.h`）：**按住鼠标键、且光标落在目标窗口的非客户区
（标题栏 / 边框）里时，本轮先不贴**，松手后立刻恢复。
注意判的是"在窗口非客户区"，**不是**"在矩形之外" —— 后者会把"光标甩到副屏"也算进去，
而那种情况必须照常裁剪（把光标拽回游戏），否则按着左键开火时一旦光标跑出去就再也锁不回来。

> 在"可见外框"或"整个窗口"模式下标题栏本就在范围内，该跳过条件主要针对"仅客户区"模式。

不满足条件时调用 `ClipCursor(nullptr)` 解除限制。

事件驱动 + 高频守卫：**待机 / 停用态由 `SetWinEventHook` 同时监听 `EVENT_SYSTEM_FOREGROUND` 与 `EVENT_SYSTEM_DESKTOPSWITCH`（`WINEVENT_OUTOFCONTEXT`）事件推送，定时器彻底停表（0 Hz 唤醒，且 UAC / `Win+L` 返回后自动恢复）**；一旦目标进入前台（锁定或临时解锁态），热键与输入边沿采样固定保持 `10 ms` 级高频响应，同时按用户设定的「重锁校验间隔」（`PollLockedMs`，默认 `10 ms`，可调 `10–100 ms`）经 `GetClipCursor` 脏检查与窗口矩形缓存，仅在裁剪矩形被外部修改或窗口变化时才重算并写入 `ClipCursor`。
只有「前台窗口属于目标进程」+「总开关打开」+「没在解锁态」三条同时满足才会锁定。

为什么解锁态也要保持高频采样：边沿检测（"刚按下"、"刚松开"）比持续判定更依赖采样率。
早期版本在解锁态退回 120 ms，一次约 50–80 ms 的快速按键可能整个落在两次轮询之间被漏采，
表现为"按了热键没反应、时灵时不灵"。所以只要**正在锁定或已解锁**就保持 `10 ms` 级输入边沿采样；切离目标后 150 ms 自动恢复 0 Hz 待机。

### 为什么用力甩鼠标也不该甩出去（三道防线）

`ClipCursor` 是全局资源，**任何进程都能清掉它**（游戏引擎、反作弊覆盖层、输入法都会）。
我们在锁定态会按 `PollLockedMs` 周期经 `GetClipCursor` 核验当前系统裁剪矩形是否被改动或清空，一旦被清立即重贴，所以真正的风险是"**裁剪被清掉后到下一轮检测之间**"那段时间 ——
快速甩鼠标时，光标就是在这段空隙里窜到副屏去的。三道防线：

1. **重锁校验间隔默认 10 ms**（范围 `10–100 ms`，受限于 Windows `USER_TIMER_MINIMUM`）。这段空隙的上限就是它，等于"光标能跑多远"的时间预算。
   > 顺带一提：早期原型脚本用 50 ms 轮询加 `GetWindowRect` 整窗矩形，窗口最大化时边界延伸到屏幕外才掩盖了空隙；切换到精细边界（可见外框 / 客户区）后，把重锁校验压到 10 ms 才能确保高速甩鼠不窜出。
2. **前台离开目标后有 150 ms 迟滞**：覆盖层 / 反作弊弹窗 / 输入法会瞬间抢一次前台，
   如果当场 `ClipCursor(nullptr)`，这一瞬间的快甩就能把光标甩出去。现在要求"连续离开 150 ms"
   才真的解锁；真的 Alt+Tab 切走时人感觉不到这点延迟。
3. **光标在窗口外时照常裁剪**（只有"按住鼠标键 + 光标在标题栏/边框上"这一种组合才跳过）。
   所以按着左键开火时即使光标一时跑到外面，也会被立刻拽回游戏 —— 不会"跑出去就锁不回来"。

### 多显示器 / 不同缩放（DPI）

程序在启动时声明 **Per-Monitor V2** 感知（`EnableBestDpiAwareness()`，动态加载
`SetProcessDpiAwarenessContext`，并通过 `GetDpiForWindow` 精确读取所在显示器 DPI）。带来的两个好处：

- **跨屏拖动全矢量无损缩放**：把窗口拖到另一块 DPI 不同的显示器时，系统发
  `WM_DPICHANGED`，渲染器直接按新屏物理 DPI 重建原生 ClearType 字体（实测 `capMid` 光学居中）与矢量画布，
  同时通过 `AdjustWindowRectExForDpi` 精确反推窗口外框，保证客户区尺寸恒等于当前 DIP 尺寸，无模糊、无错位。
- **锁定坐标永远正确**：PMv2 下所有坐标恒为物理像素，与 `ClipCursor` 同一套坐标系。

> 为什么不用"不感知 + GDI 整体缩放"（更省事）：那会引入 DPI 虚拟化，而
> `ClipCursor` 是否参与虚拟化没有可靠保证 —— 一旦它不参与，锁定矩形在非 96 DPI 屏上
> 就会算错，等于砸掉主功能。PMv2 是结构上安全的那个选择。

### 热键捕获为什么用轮询，而不是 RegisterHotKey 或键盘消息

需要「按住持续生效」的语义，`RegisterHotKey` 只有按下事件，做不到。

而单纯依赖键盘消息录制热键有多重隐患：`Alt` 会触发系统菜单（`WM_SYSKEYDOWN`/`SC_KEYMENU`），纯修饰键组合（如 `Ctrl+Alt`）与鼠标侧键也难以统一处理。
所以这里采用**定时器轮询 `GetAsyncKeyState` 的状态机**（`HotkeyCapture`）：
每 15 ms 抓一次 256 个虚拟键的快照喂给 `HotkeyCapture::Tick()`，同时：
- **初始按键隔离**：启动录制时记录当前已按下的键（例如用键盘 `Space`/`Enter` 激活按钮时），直到该键松开前不计入热键，彻底避免把激活键误录成热键；
- **录制期屏蔽系统菜单与关闭**：拦截 `WM_SYSKEYDOWN`/`WM_SYSKEYUP`/`WM_SYSCHAR`/`SC_KEYMENU`/`SC_CLOSE`，防止按 `Alt` 或 `Alt+F4` 弹出系统菜单或误关窗口；
- **点击取消权威吞掉松手事件**：因为 `Esc` 本身是合法热键，取消录制改为点击任意位置，并通过 `g_swallowNextUp` 吞掉配对 `WM_LBUTTONUP`，绝不误触底下控件。

状态机里有两个必须小心的点，都已写成单元与性质测试用例：

1. **全部松开的瞬间**，当前按键快照是空的——如果直接用快照覆盖已记录的修饰键，
   整个组合会被清空。所以修饰键用**累积**而不是覆盖。
2. **先松一个修饰键再松另一个**（比如先松 Alt 再松 Ctrl），
   覆盖式记录会丢掉先松掉的那个。累积式就没这个问题。

### 勾选状态合并

列表只显示运行中的进程，所以「进程当前没运行」时它在列表里是找不到的。
合并勾选状态时必须**保留列表里不存在的关键字**，否则用户一刷新，
没开游戏的目标就被清空了。这条也有专门的测试用例（`TestMergeSelection`）。

### 四处防呆

1. **未选目标**（`NoTarget`）：一个目标都没选时，状态点变红，提示"工具不会生效"，并给出勾选引导。
2. **目标未运行**（`TargetNotRunning`）：选了目标但它没启动，状态点变橙，引导"请先启动游戏"。
3. **热键有风险**（`IsRiskyHotkey`）：把单个非修饰键（如 `Esc`）设成热键时，
   右侧出现橙色警告，提醒可能与游戏内的按键冲突。
4. **前台优先**（v6 新增）：判定"目标在不在运行"时，**前台进程本身就算在运行**。

第 4 条修的是一个真实故障：进程列表是"工具启动那一刻"的快照，
只在手动刷新时更新。所以如果你**先开工具、后开游戏**，
列表里没有 crossfire，工具就会一直显示"它没在运行"——
哪怕游戏窗口就在眼前，也完全不锁定。

现在只要游戏切到前台，工具立刻认出来并开始锁定，不需要你点刷新。

这些判定都在 `src/core/guidance.cpp` 里，纯输入 → 输出，可单测。

### 界面

全窗口采用**延迟加载 GDI+ 矢量（Apple $G^2$ 连续曲率圆角）+ 原生 Win32 ClearType 批量排版**渲染（无旧控件割裂感、无调整大小闪烁、完整支持 `WM_PRINTCLIENT`，最小化到托盘后自动卸载 `gdiplus.dll` 释放内存），Win11 下通过 `LoadLibraryExW(..., LOAD_LIBRARY_SEARCH_SYSTEM32)` 安全加载 `dwmapi.dll` 启用原生圆角与深/浅标题栏融合。

## 已知限制

- **不支持无窗口进程的自动发现**：列表只枚举有可见且非 Cloaked 窗口的进程。要锁定没有窗口的
  后台程序，请用「+ 添加程序文件…」手动指定 exe。
- **不区分同名多实例**：目标是按**进程名**匹配的，同名进程（如多个 `game.exe`）
  会被一视同仁，无法只锁其中一个。
- **列表不后台轮询扫描**：只在启动、点「刷新列表」、以及"前台是已选但标着未运行的目标"时重扫窗口列表；但后台锁定与托盘运行态始终同步 `Toolhelp32` 进程快照，游戏启动/退出后状态判定实时准确，待机仍保持 0 Hz 定时器唤醒、CPU 占用接近 0。

## 测试与验证

自动化测试覆盖纯逻辑层、配置 IO 与布局命中状态机（835 条断言 + 14,000+ 次性质不变量试探），运行 `test.bat` 即可一键复现。

## 安全性说明（会被反作弊封号吗？）

**核心原则：全程零 `OpenProcess`、零钩子、零注入、零输入模拟，只使用公开文档化的标准 Win32 API。** 下面是基于代码与 PE 导入表（IAT）逐行核对的事实依据。

### 它只做这些事，全部是公开的标准 Win32 API

| 做什么 | 用的 API |
|---|---|
| 接收前台窗口与桌面切换事件（0 Hz 待机） | `SetWinEventHook(EVENT_SYSTEM_FOREGROUND / EVENT_SYSTEM_DESKTOPSWITCH, WINEVENT_OUTOFCONTEXT)` |
| 将前台窗口 PID 映射为进程名（**零 `OpenProcess`**） | `GetForegroundWindow` + `GetWindowThreadProcessId` + `CreateToolhelp32Snapshot` / `Process32FirstW` / `Process32NextW` |
| 读窗口矩形（决定锁到哪） | `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)`、`GetWindowRect` 或 `GetClientRect` + `ClientToScreen` + `IsIconic` |
| 脏检查并限制光标活动范围 | `GetClipCursor` + `ClipCursor` |
| 仅锁定/录制态读热键实时状态 | `GetAsyncKeyState`（全局启停 / 快速锁定使用无钩子 `RegisterHotKey`） |
| 裁剪自身内存工作集（最小化到托盘时） | `SetProcessWorkingSetSize`（只作用于 `GetCurrentProcess()`） |

### 反作弊真正在意的事，一件都没做

| 反作弊关注点 | CursorLock |
|---|---|
| 打开游戏进程句柄 | ❌ **零 `OpenProcess`**（连只读内核句柄都不申请，不触发内核 `ObRegisterCallbacks` 回调） |
| DLL 注入 / 远程线程 | ❌ 零调用（无 `CreateRemoteThread` / `VirtualAllocEx` / `SetWindowsHookEx`） |
| 读写游戏内存 | ❌ 零调用（无 `ReadProcessMemory` / `WriteProcessMemory`） |
| 模拟键鼠输入（宏、自瞄） | ❌ 零调用（无 `SendInput` / `mouse_event` / `keybd_event`） |
| 移动光标位置 | ❌ 零调用（无 `SetCursorPos`） |
| 全局键盘/鼠标钩子 | ❌ 零调用（无 `WH_KEYBOARD_LL` / `WH_MOUSE_LL`） |
| 加载驱动 / 调试器附加 / 未公开内核查询 | ❌ 零调用（无 `NtQuerySystemInformation`） |

静态链接仅 7 个基础系统 DLL（`user32` / `gdi32` / `comdlg32` / `ole32` / `shell32` / `advapi32` / `kernel32`）外加延迟加载 `gdiplus.dll`（动态加载的 `dwmapi.dll` / `winmm.dll` 均使用 `LOAD_LIBRARY_SEARCH_SYSTEM32` 防范 DLL 劫持）。编译后可用以下任一命令审计 PE 导入表与动态解析调用，GitHub Actions CI 每次提交也会自动执行该门禁：

```bat
python tools/check_iat.py CursorLock.exe --src src
dumpbin /imports CursorLock.exe
```

### 三个可能引起疑问的 API

**`ClipCursor`** —— 它限制的是光标的**活动范围**，不是控制鼠标。很多游戏在**全屏模式下自己就在调用它**
（这正是为什么全屏游戏不会有"指针跑出去"的问题）。它不是自瞄、不是宏，也不产生任何输入事件。

**`GetAsyncKeyState`** —— 只读按键的**当前状态**，不记录历史、不挂钩子、不外发，且只在目标位于前台（或正在录制热键）时调用。
真正的全局键盘监听会用 `SetWindowsHookEx(WH_KEYBOARD_LL)` —— **本项目一次都没用**。

**`CreateToolhelp32Snapshot` + `SetWinEventHook(WINEVENT_OUTOFCONTEXT)`** —— 均为微软公开文档化的标准用户态 API，**不打开目标进程句柄、不往任何进程注入 DLL**（`WINEVENT_OUTOFCONTEXT` 保证事件由系统发回本进程消息循环）。任务管理器、输入法、辅助功能与录屏软件都在使用。

### 为什么不用注入式工具

像 D3DWindower 这类工具会往游戏进程里注入 DLL，**会被 TP / ACE 等反作弊判定为异常模块，有封号风险**。
CursorLock 与游戏进程**完全隔离**：连目标进程句柄都不打开，只是"某个进程在前台时，把系统光标活动矩形限制在它的窗口范围内"。

### 关于 ACE（腾讯反作弊预启动模式）

**CF 端游现在 TP 与 ACE 并存**，而且腾讯从 2024 年 9 月起在 CF 首发了
「**反作弊预启动模式**」—— 它是 ACE 的功能，**随电脑开机启动**，
会扫描从系统启动到登录游戏全过程中的进程。

这对本工具意味着两件事：

1. **如果你打开了「开机自动启动」**，CursorLock 会落在 ACE 预启动扫描范围内。
   **建议保持关闭**（这也是默认值）—— 只在准备玩游戏前手动打开。
2. **ACE 有内核驱动 + 行为检测（含 AI 模型），比 TP 更主动**。
   但它检测的核心仍然是：进程句柄/内存访问、DLL 注入、驱动加载、输入模拟、已知外挂特征 ——
   这些 CursorLock 一件都没做，且连 `OpenProcess` 都已彻底移除（见上表及 `dumpbin /imports` 审计结果）。

**CursorLock 与系统交互的唯一锁定动作**就是在游戏前台时通过 `GetClipCursor` / `ClipCursor` 维持光标边界。
微软 PowerToys、Dual Monitor Tools、显卡驱动面板、录屏软件与全屏游戏本身都在做同样的事。

### 降低风险的建议

1. **「开机自动启动」保持关闭** —— 避免落在 ACE 预启动的扫描窗口里（默认就是关的）
2. **玩之前打开，玩完退出** —— 减少与游戏共存的时间，别长期常驻
3. **能用游戏自带的全屏模式就别开这个工具** —— 全屏时 Windows 自己会锁光标，工具是多余的
4. **不要同时开其他第三方工具**（宏、加速器、画质补丁）—— 那些才是真正的封号风险来源
5. 代码全部在 `src/`，可以自己审或请人审

### 诚实的边界

**ACE 比 TP 更激进** —— 它有内核驱动、行为检测和 AI 模型，能看到的比传统反作弊更多。
上面列的是"这个程序做了什么"的技术事实，据此判断它不落在 ACE 的检测维度上，
但反作弊的判定规则不公开，**任何第三方程序都无法给出 100% 保证**。

如果这个账号对你极其重要，最稳妥的组合是：
**关掉开机自启 + 只在玩之前打开 + 先用小号观察一段时间**。

## License

MIT
