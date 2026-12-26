# Security Policy · 安全策略

## Supported Versions / 支持版本

| Version | Supported |
|---------|-----------|
| Latest Release | ✅ |
| Older Releases | ❌ |

## Behavioral Boundary / 行为边界

CursorLock operates strictly in user mode using documented Windows APIs and **does not inject into or modify any target process**:

- **No process injection or handles**: Never calls `OpenProcess`, `ReadProcessMemory`, `WriteProcessMemory`, `VirtualAllocEx`, or `CreateRemoteThread`. Process names are resolved via `CreateToolhelp32Snapshot`.
- **No global input hooks or simulation**: Never calls `SetWindowsHookEx`, `SendInput`, `mouse_event`, `keybd_event`, or `SetCursorPos`.
- **Standard window & cursor APIs only**: Uses `SetWinEventHook` (`WINEVENT_OUTOFCONTEXT`) for foreground/desktop-switch events, `DwmGetWindowAttribute` / `GetWindowRect` / `GetClientRect` for window bounds, `ClipCursor` for cursor confinement, and `GetAsyncKeyState` / `RegisterHotKey` for user hotkeys.
- **Auditable imports**: Run `python tools/check_iat.py CursorLock.exe` or `dumpbin /imports CursorLock.exe` to verify the complete import table.

CursorLock 严格运行在用户态，仅调用公开的标准 Win32 API，**不注入、不附加、不修改任何目标进程**：

- **无进程注入与句柄操作**：不调用 `OpenProcess`、不读写目标内存、无远程线程；仅通过 `CreateToolhelp32Snapshot` 识别进程名。
- **无全局钩子与输入模拟**：不调用 `SetWindowsHookEx`、`SendInput`、`mouse_event`、`keybd_event` 或 `SetCursorPos`。
- **可核验**：编译后可直接通过 `tools/check_iat.py` 或 `dumpbin /imports CursorLock.exe` 核对完整导入表。

> Disclaimer: Third-party security or anti-cheat policies are outside our control; no external utility can guarantee compatibility with every policy update.  
> 免责提示：第三方安全软件或反作弊策略由厂商单方面决定，任何外部工具都无法提供 100% 绝对担保。

## Reporting a Vulnerability / 漏洞上报

Please do **not** open a public issue with exploit details. Use GitHub **Security → Report a vulnerability** (or open a high-level `[Security]` issue without exploit code) including your Windows version, CursorLock version, and reproduction steps.
