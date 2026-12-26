# 参与贡献 · Contributing

感谢你关注 CursorLock！这个项目很小，但欢迎合理的改进。

## 开发环境

- **Windows** + **Visual Studio 2019 或更高**（安装时勾选「使用 C++ 的桌面开发」工作负载）。
- `build.bat` 用 `vswhere` 自动定位 MSVC 与 Windows SDK，**无需手工配环境变量**。
- 本机命令行若被安全策略限制无法调用 `cmd.exe`，可手工设 `INCLUDE` / `LIB` / `PATH` 后用 `cl` 直接编译（见 `README.md` 的「编译」一节）。

## 构建与测试

```bash
build.bat      # 编译主程序 -> CursorLock.exe（/W4 /WX 零警告）
test.bat       # 编译并运行单元测试与性质不变量测试（当前 445 条断言）
```

## 代码规范

- 纯 Win32 API + C++17，**单一静态链接 exe**（`/MT`），不引入第三方运行时依赖。
- 编译必须 **`/W4 /WX`（零警告即错误）**。任何新代码都不能带来警告。
- 分层结构：
  - `src/core/` —— 纯逻辑（含布局/命中状态机 `ui_state`），**不依赖任何窗口 API**，可被控制台测试程序直接调用。
  - `src/ui/` —— Direct2D/DirectWrite 渲染与 Win32 外壳交互。
- **测试驱动**：`src/core/` 的改动必须配套单元测试（`tests/tests.cpp`，沿用 `CHECK` 宏）。
  `src/ui/` 的改动请在真实 Windows 上手动验证后再提交。

## 改图标

应用图标是**资源**，不是运行时画的：

- `CursorLock.ico` —— 图标本体（16/24/32/48/256 多尺寸、带 alpha）
- `tools/make_icon.py` —— 图标生成器，纯 Python 标准库、无第三方依赖
- `CursorLock.rc` —— 资源脚本，同时含图标（`IDI_APPICON`）与 exe 版本信息
- `resource.h` —— 资源 ID，`.rc` 与 `src/ui/mainwindow.cpp`（通过 `../../resource.h`）共用

想改形状或颜色，请改生成器后重新生成，并**同步** `src/ui/tray.cpp` 的
`CreateAppIcon()` 与 `src/ui/theme.h` 的 `AppIconAmber`（它是资源图标缺失时的运行时回退，两者保持一致才不会出现
「文件管理器一个样、程序里一个样」）：

```bash
python tools/make_icon.py     # 重新生成 CursorLock.ico
build.bat                     # 重新编译；cl 会自动调 rc.exe 把 .rc/.ico 打进 exe
```

> 只重编源码不重新过 `CursorLock.rc`，图标**不会**更新。
> `CursorLock.rc` 请保持纯 ASCII：`rc.exe` 默认按 ANSI 读它，写中文会让
> exe 属性里的版本信息显示成乱码。

## 提交与 PR

1. Fork 后在独立分支开发，分支名建议 `fix/xxx` 或 `feat/xxx`。
2. 提交信息用中文或英文均可，说明「为什么改」比「改了什么」更重要。
3. 打开 PR 前请确认：
   - `build.bat` 零警告、`test.bat` 全绿；
   - 仅在 core 层改逻辑时补充了对应测试；
   - 文档（`README.md` / `CHANGELOG.md`）已同步。
4. 安全边界：**严禁引入任何进程注入、内存读写、`OpenProcess`、全局 API 钩子（`SetWindowsHookEx`）、键鼠模拟（`SendInput`）或驱动**，编译后可用 `dumpbin /imports CursorLock.exe` 复核导入表。详见 `SECURITY.md`。

## 行为准则

参与本仓库即视为同意遵守 [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md)。
