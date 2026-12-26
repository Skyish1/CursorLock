# 安全策略 · Security Policy

## 支持版本

| 版本 | 是否仍受支持 |
|------|--------------|
| 最新 Release | ✅ |
| 更早版本 | ❌（请先升级到最新版复现） |

## CursorLock 到底做了什么（行为边界）

CursorLock 只使用公开、文档化的标准 Win32 API，**全程零 `OpenProcess`、不向游戏进程申请任何内核句柄**：

1. **事件驱动前台监听与零句柄进程识别**：使用 `SetWinEventHook(EVENT_SYSTEM_FOREGROUND, WINEVENT_OUTOFCONTEXT)` 接收系统前台切换通知，并通过 `CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)` 快照将 PID 映射为进程名——**从不对游戏进程调用 `OpenProcess`、`QueryFullProcessImageName` 或申请任何权限句柄**。
2. **窗口范围读取与光标裁剪**：读取前台目标窗口矩形（默认 `GetWindowRect` 整窗矩形，可选 `GetClientRect` + `ClientToScreen` 仅客户区），在 `GetClipCursor` 脏检查确认需要更新时调用 `ClipCursor` 限制光标活动范围；离开目标或触发解锁热键时调用 `ClipCursor(nullptr)` 释放。
3. **非钩子按键状态读取**：仅在目标在前台（或热键录制期）通过 `GetAsyncKeyState` 读取解锁热键实时状态，不挂载任何全局键盘/鼠标钩子。
4. **自身内存裁剪**：最小化到托盘时仅对自身进程调用 `SetProcessWorkingSetSize(-1, -1)` 裁剪工作集。

**反作弊真正在意的高危行为，一件都没做**：无 `OpenProcess`、无 DLL 注入、无远程线程、无 `SetWindowsHookEx` 钩子、无 `SendInput`/`mouse_event`/`keybd_event` 键鼠模拟、无 `SetCursorPos`、无驱动、无内存读写、无调试器附加。任何人编译后均可直接运行 `dumpbin /imports CursorLock.exe` 核验导入表（IAT）。

> 关于 ACE（腾讯反作弊预启动模式）：仍建议**保持关闭开机自启**、玩前打开玩后退出、且不要与任何修改器/宏/训练器同时运行。反作弊判定规则不公开，任何第三方软件都无法提供 100% 绝对担保。

## 漏洞上报

- **请不要**在公开 Issue 里披露具体漏洞细节。
- 请通过 GitHub 的 **Security → Report a vulnerability**（私有漏洞上报）提交；
  若仓库未开启该功能，可在 Issue 中用「[Security]」前缀描述现象（勿附利用代码）。
- 上报时请包含：Windows 版本、CursorLock 版本、复现步骤、影响范围。

我们会尽快确认并修复，修复后随 Release 发布并在 `CHANGELOG.md` 中说明。
