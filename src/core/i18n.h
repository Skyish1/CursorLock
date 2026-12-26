/* CursorLock - core/i18n.h | 零分配中英双语词表（简体中文 / English） */
#pragma once

namespace i18n {

struct Strings {
    const wchar_t* appTitle;
    const wchar_t* tabLock;
    const wchar_t* tabSettings;
    const wchar_t* badges[6];       /* Locked, TempUnlock, TargetNotRunning, Disabled, NoTarget, Idle */
    const wchar_t* trayTips[6];     /* Locked, TempUnlock, TargetNotRunning, Disabled, NoTarget, Idle */
    const wchar_t* trayOpen;
    const wchar_t* trayEnable;
    const wchar_t* trayQuit;
    const wchar_t* disabledSub;
    const wchar_t* unlockPrefix;
    const wchar_t* unlockTailFmt;
    const wchar_t* procHdrExact;
    const wchar_t* procHdrSub;
    const wchar_t* procCountFmt;
    const wchar_t* searchHint;
    const wchar_t* searchActive;
    const wchar_t* emptyNoWin;
    const wchar_t* emptyNoMatch;
    const wchar_t* notRunning;
    const wchar_t* btnRefresh;
    const wchar_t* btnAdd;
    const wchar_t* btnClear;
    const wchar_t* dlgFilter;       /* double-null terminated in code */
    const wchar_t* dlgTitle;
    const wchar_t* clearMsg;
    const wchar_t* clearTitle;

    const wchar_t* secHotkeys;
    const wchar_t* rowUnlockHk;
    const wchar_t* capPrompt;
    const wchar_t* riskyWarn;
    const wchar_t* rowHoldMs;
    const wchar_t* rowToggleHk;
    const wchar_t* rowQuickLockHk;
    const wchar_t* capKbPrompt;
    const wchar_t* notSet;

    const wchar_t* secBehavior;
    const wchar_t* rowLang;
    const wchar_t* langSegs[2];
    const wchar_t* rowTheme;
    const wchar_t* themeSegs[3];
    const wchar_t* rowBounds;
    const wchar_t* boundsSegs[3];
    const wchar_t* swLabels[7];

    const wchar_t* secPoll;
    const wchar_t* rowPollLock;
    const wchar_t* rowPollIdle;

    const wchar_t* toastMsgs[7];    /* Locked, Unlocked, QuickLocked, QuickLockedMonitor, QuickUnlocked, Enabled, Disabled */
    const wchar_t* quickLockMonitorLabel;
    const wchar_t* quickLockEnter;
    const wchar_t* quickLockExit;
    const wchar_t* matchedProcFmt;
    const wchar_t* toastHkInvalid;
    const wchar_t* toastHkConflict;
    const wchar_t* toastHkRegFailed;
    const wchar_t* toastSaveFailed;

    const wchar_t* rowConfigDir;
    const wchar_t* cfgKindDefault;
    const wchar_t* cfgKindPortable;
    const wchar_t* cfgKindCustom;
    const wchar_t* btnOpenDir;
    const wchar_t* btnChangeDir;
    const wchar_t* btnResetDir;
    const wchar_t* dlgPickConfigDir;
    const wchar_t* dlgConfigExistsTitle;
    const wchar_t* dlgConfigExistsBody;
    const wchar_t* toastConfigMoved;
    const wchar_t* toastConfigLoaded;
    const wchar_t* toastConfigReset;
    const wchar_t* toastConfigUnwritable;
};

inline const Strings& Get(bool english) {
    static const Strings kZh = {
        L"光标锁 CursorLock", L"锁定", L"设置",
        { L"已锁定", L"已解锁", L"等待启动", L"已停用", L"未选目标", L"待机" },
        { L"已锁定", L"临时解锁中", L"目标未运行", L"已停用", L"未选择目标", L"待机" },
        L"打开主界面", L"启用锁定", L"退出",
        L"开启右侧开关后自动接管光标围栏",
        L"临时解锁", L"· 点按放开 / 长按 %u ms",
        L"目标程序 · 精确匹配", L"目标程序 · 包含匹配", L"已选 %zu · 运行中 %d",
        L"搜索进程名或窗口标题 (Ctrl+F)", L"输入进程名或标题筛选…",
        L"暂无运行中的可见窗口，点击下方「添加程序…」手动指定", L"没有匹配的程序，按 Esc 清空筛选",
        L"未运行", L"刷新列表", L"+ 添加程序…", L"清空已选",
        L"可执行文件 (*.exe)\0*.exe\0所有文件 (*.*)\0*.*\0", L"选择要锁定的程序",
        L"确定清空所有已保存的锁定目标？", L"清空已选",

        L"热键控制", L"临时解锁热键", L"请按下快捷键…",
        L"⚠ 单键在游戏内易误触发，建议组合修饰键或鼠标侧键",
        L"长按保持阈值", L"启停总开关热键", L"快速锁定热键", L"请按键盘快捷键…", L"未设置",

        L"外观与行为", L"界面语言", { L"简体中文", L"English" },
        L"外观主题", { L"深色", L"浅色", L"跟随" },
        L"锁定范围", { L"可见窗", L"整窗", L"客户区" },
        { L"精确匹配进程名（默认包含匹配）", L"记住上次选择的目标", L"开机自动启动", L"启动时最小化到托盘", L"关闭窗口时最小化到托盘",
          L"状态变化时显示悬浮提示", L"状态变化时播放提示音" },

        L"检测频率 · Shift+点击或滚轮快速调节",
        L"重锁校验间隔（越小越稳）", L"待机兜底轮询（事件驱动默认 0Hz）",

        { L"已锁定光标", L"已解锁光标", L"已快速锁定", L"已锁定当前屏幕", L"已退出快速锁定", L"光标锁已启用", L"光标锁已停用" },
        L"当前屏幕",
        L"快速锁定当前屏幕", L"退出快速锁定",
        L"匹配：%ls",
        L"全局热键仅支持键盘组合键",
        L"热键冲突：已与其他快捷键重复",
        L"热键注册失败，可能已被其他程序占用",
        L"配置保存失败，请检查权限或磁盘空间",

        L"配置文件位置",
        L"默认", L"便携", L"自定义",
        L"打开", L"更改...", L"恢复默认",
        L"选择配置文件保存目录",
        L"CursorLock — 配置文件已存在",
        L"目标目录已存在 CursorLock.ini。\n\n点击「是」载入该目录中的配置；\n点击「否」用当前配置覆盖。",
        L"配置目录已更新",
        L"已切换并载入目标目录配置",
        L"已恢复默认配置目录",
        L"所选目录无法写入，请选择其他位置"
    };
    static const Strings kEn = {
        L"CursorLock", L"Lock", L"Settings",
        { L"Locked", L"Unlocked", L"Waiting", L"Disabled", L"No Target", L"Idle" },
        { L"Locked", L"Unlocked", L"Target Not Running", L"Disabled", L"No Target", L"Idle" },
        L"Open CursorLock", L"Enable Lock", L"Quit",
        L"Turn on the switch to confine the cursor",
        L"Unlock", L"· Hold %u ms to latch",
        L"Targets · Exact Match", L"Targets · Contains", L"%zu selected · %d running",
        L"Search process or window title (Ctrl+F)", L"Type process name or title…",
        L"No visible windows. Click \"+ Add App…\" below.", L"No matches. Press Esc to clear filter.",
        L"Not running", L"Refresh", L"+ Add App…", L"Clear",
        L"Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0", L"Select App to Lock",
        L"Clear all saved lock targets?", L"Clear Targets",

        L"Hotkeys", L"Temporary Unlock", L"Press hotkey…",
        L"⚠ Single key may misfire in games; add modifier or side key",
        L"Hold-to-Latch", L"Global Toggle Hotkey", L"Quick-Lock Hotkey", L"Press keyboard key…", L"Not Set",

        L"Appearance & Behavior", L"Language", { L"简体中文", L"English" },
        L"Appearance", { L"Dark", L"Light", L"Auto" },
        L"Lock Bounds", { L"Visible", L"Window", L"Client" },
        { L"Exact process name match", L"Remember selected targets", L"Launch at Windows startup", L"Start minimized to tray", L"Minimize to tray on close",
          L"Show status toast overlay", L"Play status feedback sound" },

        L"Polling · Shift+Click or scroll to step",
        L"Clip re-check interval", L"Idle fallback (0Hz event-driven)",

        { L"Cursor Locked", L"Cursor Unlocked", L"Quick-Locked", L"Monitor Locked", L"Quick-Lock Off", L"CursorLock On", L"CursorLock Off" },
        L"Current Monitor",
        L"Quick-Lock Monitor", L"Exit Quick-Lock",
        L"Matched: %ls",
        L"Global hotkeys require a keyboard key",
        L"Hotkey conflict with another shortcut",
        L"Failed to register hotkey (in use by another app)",
        L"Failed to save configuration",

        L"Config folder",
        L"Default", L"Portable", L"Custom",
        L"Open", L"Change...", L"Reset",
        L"Choose configuration folder",
        L"CursorLock — Config Already Exists",
        L"CursorLock.ini already exists in the selected folder.\n\nClick Yes to load that config, or No to overwrite it with your current settings.",
        L"Config folder updated",
        L"Switched and loaded existing config",
        L"Reset to default config folder",
        L"Selected folder is not writable"
    };
    return english ? kEn : kZh;
}

} // namespace i18n
