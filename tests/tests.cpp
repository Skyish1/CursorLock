/* CursorLock 单元测试（控制台） */
#include <windows.h>

#include "../src/core/text.h"
#include "../src/core/keyword.h"
#include "../src/core/hotkey.h"
#include "../src/core/settings.h"
#include "../src/core/guidance.h"
#include "../src/core/i18n.h"
#include "../src/core/lockpolicy.h"
#include "../src/core/ui_state.h"
#include "../src/ui/config_io.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static void ClearKeys(bool k[256])
{
    for (int i = 0; i < 256; ++i) k[i] = false;
}

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (cond) { ++g_pass; }                                           \
        else {                                                            \
            ++g_fail;                                                     \
            printf("  [FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                 \
    } while (0)

static void TestTrim()
{
    printf("- Trim\n");
    CHECK(Trim(L"  abc  ") == L"abc");
    CHECK(Trim(L"\t\n abc \r\n") == L"abc");
    CHECK(Trim(L"") == L"");
    CHECK(Trim(L"   ") == L"");
    CHECK(Trim(L"abc") == L"abc");
    CHECK(Trim(L" a b ") == L"a b");
}

static void TestToLower()
{
    printf("- ToLower\n");
    CHECK(ToLower(L"ABC") == L"abc");
    CHECK(ToLower(L"CrossFire.EXE") == L"crossfire.exe");
    CHECK(ToLower(L"") == L"");
    CHECK(ToLower(L"123-_") == L"123-_");
}

static void TestFileNameNoExt()
{
    printf("- FileNameNoExt\n");
    CHECK(FileNameNoExt(L"C:\\games\\crossfire.exe") == L"crossfire");
    CHECK(FileNameNoExt(L"crossfire.exe") == L"crossfire");
    CHECK(FileNameNoExt(L"C:/games/foo.exe") == L"foo");
    CHECK(FileNameNoExt(L"noext") == L"noext");
    CHECK(FileNameNoExt(L"C:\\a\\b.c.d.exe") == L"b.c.d");
    CHECK(FileNameNoExt(L".hidden") == L".hidden");
    CHECK(FileNameNoExt(L"C:\\a\\") == L"");
}

static void TestParseJoin()
{
    printf("- ParseKeywordList / JoinKeywordList\n");

    std::vector<std::wstring> v;

    v = ParseKeywordList(L"");
    CHECK(v.size() == 0);

    v = ParseKeywordList(L",,,");
    CHECK(v.size() == 0);

    v = ParseKeywordList(L"a");
    CHECK(v.size() == 1 && v[0] == L"a");

    v = ParseKeywordList(L"a,b");
    CHECK(v.size() == 2 && v[0] == L"a" && v[1] == L"b");

    v = ParseKeywordList(L"a, b ,,c");
    CHECK(v.size() == 3 && v[0] == L"a" && v[1] == L"b" && v[2] == L"c");

    std::vector<std::wstring> j;
    j.push_back(L"a");
    j.push_back(L"b");
    CHECK(JoinKeywordList(j) == L"a,b");

    std::vector<std::wstring> e;
    CHECK(JoinKeywordList(e) == L"");

    CHECK(JoinKeywordList(ParseKeywordList(L"a, b ,,c")) == L"a,b,c");
}

static void TestNameMatches()
{
    printf("- NameMatchesAny\n");

    std::vector<std::wstring> kw = ParseKeywordList(L"crossfire");
    CHECK(NameMatchesAny(L"crossfire", kw));
    CHECK(NameMatchesAny(L"CrossFire", kw));
    CHECK(NameMatchesAny(L"CROSSFIRE", kw));
    CHECK(NameMatchesAny(L"crossfire_x64", kw));
    CHECK(!NameMatchesAny(L"chrome", kw));
    CHECK(!NameMatchesAny(L"", kw));

    std::vector<std::wstring> empty;
    CHECK(!NameMatchesAny(L"crossfire", empty));

    std::vector<std::wstring> spaced = ParseKeywordList(L" crossfire , cfhd ");
    CHECK(NameMatchesAny(L"crossfire", spaced));
    CHECK(NameMatchesAny(L"CFHD", spaced));
    CHECK(!NameMatchesAny(L"cf", spaced));

    std::vector<std::wstring> multi = ParseKeywordList(L"crossfire,chrome");
    CHECK(NameMatchesAny(L"chrome", multi));
    CHECK(NameMatchesAny(L"crossfire_x64", multi));
}

static void TestIndexOfName()
{
    printf("- IndexOfName\n");
    std::vector<std::wstring> names;
    names.push_back(L"crossfire");
    names.push_back(L"chrome");

    CHECK(IndexOfName(names, L"crossfire") == 0);
    CHECK(IndexOfName(names, L"CROSSFIRE") == 0);
    CHECK(IndexOfName(names, L"chrome") == 1);
    CHECK(IndexOfName(names, L"weixin") == -1);
    CHECK(IndexOfName(names, L"") == -1);
}

static void TestMergeSelection()
{
    printf("- MergeSelection\n");

    /* 1) 游戏没运行：列表里没有它，必须保留 */
    {
        std::vector<std::wstring> listed;  listed.push_back(L"chrome");
        std::vector<bool>         checked; checked.push_back(false);
        std::vector<std::wstring> old;     old.push_back(L"crossfire");

        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.size() == 1);
        CHECK(r.size() == 1 && r[0] == L"crossfire");
    }

    /* 2) 游戏在运行且勾上：保留 */
    {
        std::vector<std::wstring> listed;  listed.push_back(L"crossfire");
        std::vector<bool>         checked; checked.push_back(true);
        std::vector<std::wstring> old;     old.push_back(L"crossfire");

        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.size() == 1 && r[0] == L"crossfire");
    }

    /* 3) 游戏在运行但被取消勾选：移除 */
    {
        std::vector<std::wstring> listed;  listed.push_back(L"crossfire");
        std::vector<bool>         checked; checked.push_back(false);
        std::vector<std::wstring> old;     old.push_back(L"crossfire");

        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.empty());
    }

    /* 4) 新勾选 + 旧的未运行：两个都在 */
    {
        std::vector<std::wstring> listed;  listed.push_back(L"chrome");
        std::vector<bool>         checked; checked.push_back(true);
        std::vector<std::wstring> old;     old.push_back(L"crossfire");

        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.size() == 2);
        CHECK(r.size() == 2 && r[0] == L"chrome" && r[1] == L"crossfire");
    }

    /* 5) 大小写不同视为同一项，去重 */
    {
        std::vector<std::wstring> listed;  listed.push_back(L"CrossFire");
        std::vector<bool>         checked; checked.push_back(true);
        std::vector<std::wstring> old;     old.push_back(L"crossfire");

        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.size() == 1);
    }

    /* 6) 全空 */
    {
        std::vector<std::wstring> listed, old;
        std::vector<bool>         checked;
        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.empty());
    }

    /* 7) 列表含未运行项被取消勾选，且同时保留另一个不在列表里的旧目标 */
    {
        std::vector<std::wstring> listed;  listed.push_back(L"crossfire");
        std::vector<bool>         checked; checked.push_back(false);
        std::vector<std::wstring> old;     old.push_back(L"crossfire"); old.push_back(L"cfhd");
        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.size() == 1 && r[0] == L"cfhd");
    }
    /* 8) 列表里同时有"运行中"和"未运行"的行：只留勾上的 */
    {
        std::vector<std::wstring> listed;
        listed.push_back(L"chrome");      /* 运行中，未勾选 */
        listed.push_back(L"crossfire");   /* 未运行，勾选 */
        std::vector<bool> checked;
        checked.push_back(false);
        checked.push_back(true);
        std::vector<std::wstring> old;
        old.push_back(L"crossfire");
        old.push_back(L"chrome");

        std::vector<std::wstring> r = MergeSelection(listed, checked, old);
        CHECK(r.size() == 1);
        CHECK(r.size() == 1 && r[0] == L"crossfire");
    }
}

static void TestHotkeyText()
{
    printf("- HotkeyText\n");

    CHECK(HotkeyText(MOD_CONTROL | MOD_ALT, 0) == L"Ctrl + Alt");
    CHECK(HotkeyText(MOD_SHIFT, 0) == L"Shift");
    CHECK(HotkeyText(MOD_WIN | MOD_CONTROL | MOD_ALT | MOD_SHIFT, 0) == L"Ctrl + Alt + Shift + Win");
    CHECK(HotkeyText(0, 0) == L"未设置");

    std::wstring a = HotkeyText(MOD_CONTROL, 'A');
    CHECK(a.find(L"Ctrl + ") == 0);
    CHECK(a.find(L"A") != std::wstring::npos);

    std::wstring f = HotkeyText(0, VK_F8);
    CHECK(f.find(L"F8") != std::wstring::npos);

    std::wstring cf = HotkeyText(MOD_CONTROL, VK_F8);
    CHECK(cf.find(L"Ctrl + ") == 0);
    CHECK(cf.find(L"F8") != std::wstring::npos);

    /* 侧键：GetKeyNameTextW 对 XBUTTON 无扫描码必然失败，须有友好特判名 */
    CHECK(VkName(VK_XBUTTON1) == L"鼠标后退键");
    CHECK(VkName(VK_XBUTTON2) == L"鼠标前进键");
}

static void TestIsModifierVk()
{
    printf("- IsModifierVk\n");
    CHECK(IsModifierVk(VK_CONTROL));
    CHECK(IsModifierVk(VK_LCONTROL));
    CHECK(IsModifierVk(VK_RMENU));
    CHECK(IsModifierVk(VK_SHIFT));
    CHECK(IsModifierVk(VK_LWIN));
    CHECK(!IsModifierVk(VK_F8));
    CHECK(!IsModifierVk('A'));
}

static void TestHotkeyCapture()
{
    printf("- HotkeyCapture\n");

    bool k[256];
    UINT m = 0, v = 0;
    HotkeyCapture cap;

    /* 1) Ctrl + Alt（纯修饰键组合） */
    cap.Start();
    CHECK(cap.Active());
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_MENU] = true;
    CHECK(!cap.Tick(k, m, v));
    CHECK(cap.PendingMods() == (MOD_CONTROL | MOD_ALT));
    CHECK(cap.PendingVk() == 0);
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(m == (MOD_CONTROL | MOD_ALT));
    CHECK(v == 0);
    CHECK(!cap.Active());

    /* 2) 单个功能键 */
    cap.Start();
    ClearKeys(k); k[VK_F8] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_F8);
    CHECK(m == 0);

    /* 3) Ctrl + F8 */
    cap.Start();
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_F8] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_F8);
    CHECK(m == MOD_CONTROL);

    /* 4) Esc 也是合法键位（不再当"取消键"用），可以单独做热键 */
    cap.Start();
    ClearKeys(k); k[VK_ESCAPE] = true;
    CHECK(!cap.Tick(k, m, v));
    CHECK(cap.Active());
    CHECK(cap.PendingVk() == VK_ESCAPE);
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_ESCAPE);
    CHECK(m == 0);
    CHECK(!cap.Active());

    /* 4b) Ctrl + Esc 也要能录 */
    cap.Start();
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_ESCAPE] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_ESCAPE);
    CHECK(m == MOD_CONTROL);

    /* 5) 一直没按键：不提交，保持捕获中 */
    cap.Start();
    ClearKeys(k);
    CHECK(!cap.Tick(k, m, v));
    CHECK(!cap.Tick(k, m, v));
    CHECK(cap.Active());

    /* 6) 鼠标键被忽略，且不算"按过键" */
    cap.Start();
    ClearKeys(k); k[VK_LBUTTON] = true;
    CHECK(!cap.Tick(k, m, v));
    CHECK(cap.PendingMods() == 0);
    CHECK(cap.PendingVk() == 0);
    ClearKeys(k);
    CHECK(!cap.Tick(k, m, v));
    CHECK(cap.Active());

    /* 7) 先按功能键再补修饰键：结果应为 Ctrl + F8 */
    cap.Start();
    ClearKeys(k); k[VK_F8] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_F8] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_F8);
    CHECK(m == MOD_CONTROL);

    /* 8) 左右修饰键都要认 */
    cap.Start();
    ClearKeys(k); k[VK_LCONTROL] = true; k[VK_RMENU] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(m == (MOD_CONTROL | MOD_ALT));

    /* 9) Cancel 之后 Tick 不应再产生结果 */
    cap.Start();
    ClearKeys(k); k[VK_F8] = true;
    cap.Cancel();
    CHECK(!cap.Active());
    CHECK(!cap.Tick(k, m, v));
    CHECK(!cap.Active());

    /* 10) 先松 Alt 再松 Ctrl：组合里不能丢掉 Alt（回归用例） */
    cap.Start();
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_MENU] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k); k[VK_CONTROL] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(m == (MOD_CONTROL | MOD_ALT));

    /* 11) 先松 Ctrl 再松 Alt：同样不能丢 */
    cap.Start();
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_MENU] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k); k[VK_MENU] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(m == (MOD_CONTROL | MOD_ALT));

    /* 12) 三键组合 Ctrl+Shift+F8 */
    cap.Start();
    ClearKeys(k); k[VK_CONTROL] = true; k[VK_SHIFT] = true; k[VK_F8] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(m == (MOD_CONTROL | MOD_SHIFT));
    CHECK(v == VK_F8);

    /* 13) 鼠标侧键可录为热键：XBUTTON1（后退键）。
           —— 2026-10-13 前侧键与其他鼠标键一起被 Tick 跳过，根本录不进来。 */
    cap.Start();
    ClearKeys(k); k[VK_XBUTTON1] = true;
    CHECK(!cap.Tick(k, m, v));
    CHECK(cap.PendingVk() == VK_XBUTTON1);
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_XBUTTON1);
    CHECK(m == 0);
    CHECK(!cap.Active());

    /* 14) XBUTTON2（前进键）同样可录 */
    cap.Start();
    ClearKeys(k); k[VK_XBUTTON2] = true;
    CHECK(!cap.Tick(k, m, v));
    ClearKeys(k);
    CHECK(cap.Tick(k, m, v));
    CHECK(v == VK_XBUTTON2);
    CHECK(m == 0);
}

static void TestHoldMsSetting()
{
    printf("- Settings holdMs\n");

    /* 默认 400ms；显式值生效；过高钳到上限；0/非法回落默认；键名不敏感 */
    CHECK(ParseSettings(L"").holdMs == kHoldDef);
    CHECK(ParseSettings(L"HoldMs=800").holdMs == 800);
    CHECK(ParseSettings(L"HoldMs=100").holdMs == 100);
    CHECK(ParseSettings(L"HoldMs=3000").holdMs == 3000);
    CHECK(ParseSettings(L"HoldMs=1").holdMs == kHoldMin);     /* 边界：恰好下限 */
    CHECK(ParseSettings(L"HoldMs=99999").holdMs == kHoldMax); /* 过高 -> 上限 */
    CHECK(ParseSettings(L"HoldMs=abc").holdMs == kHoldDef);
    CHECK(ParseSettings(L"HoldMs=").holdMs == kHoldDef);
    CHECK(ParseSettings(L"holdms=700").holdMs == 700);

    /* 状态机：阈值可改，改完按新阈值判定 */
    UnlockSwitch u;
    CHECK(u.HoldMs() == kUnlockHoldMs);          /* 默认值 */
    u.SetHoldMs(1000);
    CHECK(u.HoldMs() == 1000);

    const DWORD T = 500000;
    CHECK(u.Update(true, false, true, true, T));            /* 按下 -> 立刻解开 */
    CHECK(!u.Latched());
    /* 按满 500ms：默认 400ms 阈值下算长按，但阈值已改成 1000ms -> 仍算短按 */
    CHECK(!u.Update(false, false, true, true, T + 500));
    CHECK(!u.Latched());
    CHECK(!u.Unlocked());                                   /* 短按 -> 锁回 */
    /* 按满 1000ms -> 长按 -> 保持解锁 */
    CHECK(u.Update(true, false, true, true, T + 2000));
    CHECK(u.Update(false, false, true, true, T + 3000));
    CHECK(u.Latched());
    CHECK(u.Unlocked());

    /* 非法阈值被忽略，保持原值 */
    u.SetHoldMs(0);
    CHECK(u.HoldMs() == 1000);
    u.SetHoldMs(999999);
    CHECK(u.HoldMs() == 1000);

    /* 下限 1ms 可以设进去并生效（与 Settings.kHoldMin 对齐）；
       0 仍视为非法被忽略 */
    UnlockSwitch u2;
    u2.SetHoldMs(1);
    CHECK(u2.HoldMs() == 1);
    u2.SetHoldMs(0);
    CHECK(u2.HoldMs() == 1);
}

static void TestShouldApplyClip()
{
    printf("- ShouldApplyClip\n");

    /* 没按鼠标键：一律照常裁剪（拽一下光标无害，没有东西跟着它走） */
    CHECK(ShouldApplyClip(false, false));   /* 光标在客户区内 */
    CHECK(ShouldApplyClip(false, true));    /* 光标在标题栏/边框上 */

    /* 按住鼠标键但光标在客户区内：ClipCursor 不会移动光标，照常裁剪 */
    CHECK(ShouldApplyClip(true, false));

    /* 按住鼠标键 + 光标在标题栏/边框上：跳过本轮 —— 否则会把拖动中的窗口拽跑 */
    CHECK(!ShouldApplyClip(true, true));

    /* 活跃态输入采样间隔与 ClipCursor 节流解耦回归测试 */
    CHECK(ComputeActivePollMs(60u) == 10u);   /* 调大 PollLockedMs 不拖慢按键采样 */
    CHECK(ComputeActivePollMs(100u) == 10u);
    CHECK(ComputeActivePollMs(10u) == 10u);
    CHECK(ComputeActivePollMs(5u) == 5u);
    CHECK(ComputeActivePollMs(0u) == 10u);

    CHECK(ShouldReapplyClipTick(false, 1000u, 999u, 60u));       /* 首次进入锁定：零延迟立即贴 */
    CHECK(!ShouldReapplyClipTick(true, 1059u, 1000u, 60u));      /* 未到节流窗口：跳过 */
    CHECK(ShouldReapplyClipTick(true, 1060u, 1000u, 60u));       /* 到达节流窗口：重贴 */
    CHECK(ShouldReapplyClipTick(true, 30u, 0xFFFFFFF0u, 40u));   /* DWORD 回绕安全：0x10 + 30 = 46 >= 40 */
    CHECK(!ShouldReapplyClipTick(true, 10u, 0xFFFFFFF0u, 40u));  /* DWORD 回绕安全：0x10 + 10 = 26 < 40 */
}

static void TestUnlockSwitch()
{
    printf("- UnlockSwitch\n");

    /* 时间戳由外部注入（nowMs），不读真实时钟 -> 测试可确定时间。 */
    const DWORD T0 = 100000;
    UnlockSwitch u;

    /* ---- 短按（< kUnlockHoldMs）：按住期间解开，松手立刻锁回 ---- */
    CHECK(!u.Update(false, false, true, true, T0));       /* 没按 -> 锁定 */
    CHECK(u.Update(true,  false, true, true, T0 + 20));   /* 按下 -> 立刻解开 */
    CHECK(u.Update(true,  false, true, true, T0 + 40));   /* 继续按住 -> 仍解开 */
    CHECK(!u.Latched());                                  /* 短按过程不是保持态 */
    CHECK(!u.Update(false, false, true, true, T0 + 60));  /* 松手 -> 立刻锁回 */
    CHECK(!u.Unlocked());
    CHECK(!u.Latched());

    /* 短按边界：刚好等于阈值算长按 */
    CHECK(u.Update(true,  false, true, true, T0 + 100));  /* 按下 */
    CHECK(u.Latched() == false);                          /* 还没松手，未判定 */
    CHECK(u.Update(false, false, true, true, T0 + 100 + kUnlockHoldMs));  /* 恰好按满 -> 长按 */
    CHECK(u.Latched());                                   /* 保持解锁 */
    CHECK(u.Unlocked());
    /* 松手之后继续保持（这才是"保持"的含义）——下一帧没有新边沿，状态不变 */
    CHECK(u.Update(false, false, true, true, T0 + 200 + kUnlockHoldMs));
    CHECK(u.Latched());

    /* ---- 长按保持态：再按一次热键 -> 锁回 ---- */
    CHECK(!u.Update(true,  false, true, true, T0 + 300)); /* 再按下 -> 立刻锁回 */
    CHECK(!u.Latched());
    CHECK(!u.Update(false, false, true, true, T0 + 320)); /* 松手 -> 仍是锁定 */

    /* ---- 长按保持态：在目标窗口里点一下左键 -> 锁回 ---- */
    CHECK(u.Update(true,  false, true, true, T0 + 400));  /* 按下 -> 解开 */
    CHECK(u.Update(false, false, true, true, T0 + 400 + kUnlockHoldMs)); /* 长按 -> 保持 */
    CHECK(u.Latched());
    CHECK(!u.Update(false, true,  true, true, T0 + 900)); /* 窗口内左键 -> 锁回 */
    CHECK(!u.Latched());
    CHECK(!u.Unlocked());

    /* ---- 长按保持态：在窗口外点左键（比如副屏点别的程序）-> 不锁回 ---- */
    CHECK(u.Update(true,  false, true, true, T0 + 1000));     /* 按下 -> 解开 */
    CHECK(u.Update(false, false, true, true, T0 + 1000 + kUnlockHoldMs)); /* 长按 -> 保持 */
    CHECK(u.Latched());
    CHECK(u.Update(false, true,  true,  false, T0 + 1500));    /* 光标在窗口外，点击不算 */
    CHECK(u.Latched());                                       /* 仍然保持解锁 */
    CHECK(u.Unlocked());

    /* ---- 未长按（短按过程中）在窗口外/内点左键：均不提前锁回，松手才锁回 ---- */
    {
        UnlockSwitch s2;
        CHECK(s2.Update(true,  false, true, true,  T0));             /* 按下 -> 解开 */
        CHECK(s2.Update(true,  true,  true, false, T0 + 20));        /* 短按中窗外点左键 -> 仍解开 */
        CHECK(s2.Update(true,  true,  true, true,  T0 + 40));        /* 短按中窗内点左键 -> 仍解开 */
        CHECK(!s2.Latched());
        CHECK(!s2.Update(false, false, true, true, T0 + kUnlockHoldMs - 1)); /* 紧邻下界 -> 短按锁回 */
        CHECK(!s2.Unlocked());
    }

    /* ---- DWORD 49.7 天溢出回绕 & 窗外按住左键拖入窗内不应触发 leftEdge ---- */
    {
        UnlockSwitch s3;
        const DWORD nearMax = 0xFFFFFF00u;
        CHECK(s3.Update(true,  false, true, true,  nearMax));
        CHECK(s3.Update(false, false, true, true,  nearMax + kUnlockHoldMs)); /* 无符号差值恰好等于 holdMs */
        CHECK(s3.Latched());
        CHECK(s3.Update(false, true,  true, false, nearMax + kUnlockHoldMs + 10)); /* 窗外按下左键 */
        CHECK(s3.Update(false, true,  true, true,  nearMax + kUnlockHoldMs + 20)); /* 拖入窗内：无上升沿 -> 不锁回 */
        CHECK(s3.Latched());
    }

    /* SetHoldMs 范围对齐 [1, 3000] */
    {
        UnlockSwitch s4;
        s4.SetHoldMs(3000);
        CHECK(s4.HoldMs() == 3000);
        s4.SetHoldMs(3001);
        CHECK(s4.HoldMs() == 3000);
        s4.SetHoldMs(0);
        CHECK(s4.HoldMs() == 3000);
    }

    /* ---- 长按保持态下目标失去前台 -> 复位为锁定（安全兜底）----
       上一段结束时正处于"保持解锁"态，这正是最容易忘的场景。 */
    CHECK(u.Latched());
    CHECK(!u.Update(false, false, false, true, T0 + 2050));   /* 前台不是目标 -> 复位 */
    CHECK(!u.Unlocked());
    CHECK(!u.Latched());
    /* 切回来后重新长按，仍能进入保持态 */
    CHECK(u.Update(true,  false, true, true, T0 + 2100));
    CHECK(u.Update(false, false, true, true, T0 + 2100 + kUnlockHoldMs));
    CHECK(u.Latched());
    CHECK(u.Unlocked());

    /* Reset() 强制回到锁定 */
    CHECK(u.Update(false, false, true, true, T0 + 2300 + kUnlockHoldMs));
    CHECK(u.Latched());
    u.Reset();
    CHECK(!u.Unlocked());
    CHECK(!u.Latched());

    /* Reset 之后状态机仍可用（没有任何残留的"上一帧"） */
    CHECK(u.Update(true,  false, true, true, T0 + 4000));
    CHECK(u.Unlocked());
    CHECK(!u.Update(false, false, true, true, T0 + 4060));    /* 短按 -> 锁回 */
    CHECK(!u.Unlocked());
}

static void TestSettingsDefaults()
{
    printf("- Settings defaults\n");

    Settings s = ParseSettings(L"");

    CHECK(s.enabled == true);
    CHECK(s.keywords.size() == 1);
    CHECK(s.keywords.size() == 1 && s.keywords[0] == L"crossfire");
    CHECK(s.hotkeyMods == (MOD_CONTROL | MOD_ALT));
    CHECK(s.hotkeyVk == 0);
    CHECK(s.rememberSelection == true);
    CHECK(s.autoStart == false);
    CHECK(s.startMinimized == false);
    CHECK(s.closeToTray == true);              /* 默认：点关闭按钮只最小化到托盘 */
    CHECK(s.showToast == true);                /* 默认：状态变化弹出悬浮胶囊提示 */
    CHECK(s.playSound == true);                /* 默认：状态变化播放柔和提示音（可独立关闭） */
    CHECK(s.quickLockHotkeyMods == 0);
    CHECK(s.quickLockHotkeyVk == 0);
    CHECK(s.boundsMode == LockBoundsMode::VisibleFrame); /* 默认可见窗（DWM 去 7px 透明阴影） */
    CHECK(s.holdMs == kHoldDef);               /* 长按阈值默认 400ms */
    CHECK(s.pollLockedMs == kPollLockedDef);   /* 轮询默认 10ms */
    CHECK(s.pollIdleMs == kPollIdleDef);       /* 待机默认 120ms */
}

static void TestSettingsParse()
{
    printf("- Settings parse\n");

    /* 部分字段 -> 缺的用默认值 */
    {
        Settings s = ParseSettings(L"Enabled=0\n");
        CHECK(s.enabled == false);
        CHECK(s.keywords.size() == 1 && s.keywords[0] == L"crossfire");   /* 未给 -> 默认 */
        CHECK(s.hotkeyMods == (MOD_CONTROL | MOD_ALT));
    }

    /* 关键字列表 */
    {
        Settings s = ParseSettings(L"Keywords=a, b ,,c\n");
        CHECK(s.keywords.size() == 3);
        CHECK(s.keywords[0] == L"a" && s.keywords[1] == L"b" && s.keywords[2] == L"c");
    }

    /* 显式空关键字 -> 尊重用户，不填默认值 */
    {
        Settings s = ParseSettings(L"Keywords=\n");
        CHECK(s.keywords.empty());
    }

    /* 热键 */
    {
        Settings s = ParseSettings(L"HotkeyMods=3\nHotkeyVk=27\n");
        CHECK(s.hotkeyMods == (MOD_CONTROL | MOD_ALT));
        CHECK(s.hotkeyVk == 27);
    }

    /* 布尔值各种写法 + 非法值回落默认值（同时测默认 true 与默认 false 两个字段） */
    {
        CHECK(ParseSettings(L"AutoStart=1\n").autoStart == true);
        CHECK(ParseSettings(L"AutoStart=0\n").autoStart == false);
        CHECK(ParseSettings(L"AutoStart=true\n").autoStart == true);
        CHECK(ParseSettings(L"AutoStart=yes\n").autoStart == true);
        CHECK(ParseSettings(L"AutoStart=on\n").autoStart == true);
        CHECK(ParseSettings(L"Enabled=off\n").enabled == false);
        CHECK(ParseSettings(L"Enabled=abc\n").enabled == true);         /* 默认 true 的非法值验证 */
        CHECK(ParseSettings(L"AutoStart=abc\n").autoStart == false);    /* 默认 false 的非法值验证 */
        CHECK(ParseSettings(L"StartMinimized=1\n").startMinimized == true);
        CHECK(ParseSettings(L"StartMinimized=off\n").startMinimized == false);
    }

    /* 关闭按钮行为：默认开，显式关掉才直接退出；老配置无此键 -> 默认 */
    {
        CHECK(ParseSettings(L"").closeToTray == true);
        CHECK(ParseSettings(L"Enabled=1").closeToTray == true);
        CHECK(ParseSettings(L"CloseToTray=0").closeToTray == false);
        CHECK(ParseSettings(L"CloseToTray=1").closeToTray == true);
        CHECK(ParseSettings(L"CloseToTray=false").closeToTray == false);
        CHECK(ParseSettings(L"CloseToTray=乱写").closeToTray == true);   /* 非法 -> 默认 */
        CHECK(ParseSettings(L"closetotray=0").closeToTray == false);      /* 键名不敏感 */
    }

    /* 注释行 */
    {
        Settings s = ParseSettings(L"; 这是注释\n# 也是注释\nEnabled=0\n");
        CHECK(s.enabled == false);
    }

    /* 旧格式段头（v5 由 Win32 INI API 写出）必须被忽略 */
    {
        Settings s = ParseSettings(L"[General]\nEnabled=0\nKeywords=crossfire\n");
        CHECK(s.enabled == false);
        CHECK(s.keywords.size() == 1 && s.keywords[0] == L"crossfire");
    }

    /* CRLF 与 LF 混用 */
    {
        Settings s = ParseSettings(L"Enabled=0\r\nAutoStart=1\nRememberSelection=0\r\n");
        CHECK(s.enabled == false);
        CHECK(s.autoStart == true);
        CHECK(s.rememberSelection == false);
    }

    /* 键名大小写不敏感 */
    {
        CHECK(ParseSettings(L"enabled=0\n").enabled == false);
        CHECK(ParseSettings(L"ENABLED=0\n").enabled == false);
        CHECK(ParseSettings(L"  Enabled  =  0  \n").enabled == false);
    }

    /* 无等号的行 / 空行 -> 忽略 */
    {
        Settings s = ParseSettings(L"\n\n这是垃圾行\nEnabled=0\n\n");
        CHECK(s.enabled == false);
    }

    /* 乱码（随机字节）-> 不崩，返回默认值 */
    {
        Settings s = ParseSettings(L"\x0001\x0002\xFFFF\x0003");
        CHECK(s.enabled == true);
        CHECK(s.keywords.size() == 1 && s.keywords[0] == L"crossfire");
    }
}

static void TestSettingsRoundTrip()
{
    printf("- Settings round trip\n");

    Settings a;
    a.keywords.clear();          /* 结构体默认已含 crossfire，先清空以构造确定的往返输入 */
    a.enabled           = false;
    a.keywords.push_back(L"crossfire");
    a.keywords.push_back(L"cfhd");
    a.hotkeyMods        = MOD_CONTROL;
    a.hotkeyVk          = VK_F8;
    a.rememberSelection = false;
    a.autoStart         = true;
    a.startMinimized    = true;
    a.closeToTray       = false;
    a.holdMs            = 750;
    a.pollLockedMs      = 35;
    a.pollIdleMs        = 250;
    a.theme             = ThemeMode::Light;
    a.boundsMode        = LockBoundsMode::ClientArea;
    a.toggleHotkeyMods  = MOD_CONTROL | MOD_ALT;
    a.toggleHotkeyVk    = 'L';
    a.quickLockHotkeyMods = MOD_CONTROL | MOD_SHIFT;
    a.quickLockHotkeyVk   = 'Q';
    a.showToast         = false;
    a.playSound         = false;
    a.exactMatch        = true;

    Settings b = ParseSettings(SerializeSettings(a));

    CHECK(b.enabled == a.enabled);
    CHECK(b.keywords.size() == a.keywords.size());
    CHECK(b.keywords.size() == 2 && b.keywords[0] == L"crossfire" && b.keywords[1] == L"cfhd");
    CHECK(b.hotkeyMods == a.hotkeyMods);
    CHECK(b.hotkeyVk == a.hotkeyVk);
    CHECK(b.toggleHotkeyMods == a.toggleHotkeyMods);
    CHECK(b.toggleHotkeyVk == a.toggleHotkeyVk);
    CHECK(b.quickLockHotkeyMods == a.quickLockHotkeyMods);
    CHECK(b.quickLockHotkeyVk == a.quickLockHotkeyVk);
    CHECK(b.showToast == a.showToast);
    CHECK(b.playSound == a.playSound);
    CHECK(b.exactMatch == a.exactMatch);
    CHECK(b.rememberSelection == a.rememberSelection);
    CHECK(b.autoStart == a.autoStart);
    CHECK(b.startMinimized == a.startMinimized);
    CHECK(b.closeToTray == a.closeToTray);
    CHECK(b.boundsMode == a.boundsMode);
    CHECK(b.holdMs == a.holdMs);
    CHECK(b.pollLockedMs == a.pollLockedMs);
    CHECK(b.pollIdleMs == a.pollIdleMs);
    CHECK(b.theme == a.theme);

    /* Theme 解析：默认深色，支持 light/system/auto/数字/非法兜底 */
    CHECK(ParseSettings(L"").theme == ThemeMode::Dark);
    CHECK(ParseSettings(L"Theme=light").theme == ThemeMode::Light);
    CHECK(ParseSettings(L"Theme=SYSTEM").theme == ThemeMode::System);
    CHECK(ParseSettings(L"Theme=auto").theme == ThemeMode::System);
    CHECK(ParseSettings(L"Theme=1").theme == ThemeMode::Light);
    CHECK(ParseSettings(L"Theme=2").theme == ThemeMode::System);
    CHECK(ParseSettings(L"Theme=bogus").theme == ThemeMode::Dark);

    /* LockBounds 三档解析 + 旧 LockWholeWindow 向下兼容 + 非法 LockBounds 不阻断回退 */
    CHECK(ParseSettings(L"").boundsMode == LockBoundsMode::VisibleFrame);
    CHECK(ParseSettings(L"LockWholeWindow=0").boundsMode == LockBoundsMode::ClientArea);
    CHECK(ParseSettings(L"LockWholeWindow=1").boundsMode == LockBoundsMode::WholeWindow);
    CHECK(ParseSettings(L"LockWholeWindow=0\nLockBounds=visible\n").boundsMode == LockBoundsMode::VisibleFrame);
    CHECK(ParseSettings(L"LockBounds=visible\nLockWholeWindow=0\n").boundsMode == LockBoundsMode::VisibleFrame);
    CHECK(ParseSettings(L"LockBounds=invalid\nLockWholeWindow=0\n").boundsMode == LockBoundsMode::ClientArea);
    CHECK(ParseSettings(L"LockBounds=invalid\nLockWholeWindow=1\n").boundsMode == LockBoundsMode::WholeWindow);
    CHECK(ParseSettings(L"LockWholeWindow=0\nLockBounds=invalid\n").boundsMode == LockBoundsMode::ClientArea);
    CHECK(ParseSettings(L"LockBounds=invalid\n").boundsMode == LockBoundsMode::VisibleFrame);
    CHECK(ParseSettings(L"LockBounds=window").boundsMode == LockBoundsMode::WholeWindow);
    CHECK(ParseSettings(L"LockBounds=client").boundsMode == LockBoundsMode::ClientArea);
    {
        Settings sc; sc.boundsMode = LockBoundsMode::ClientArea;
        CHECK(SerializeSettings(sc).find(L"LockWholeWindow=0") != std::wstring::npos);
        Settings sv; sv.boundsMode = LockBoundsMode::VisibleFrame;
        CHECK(SerializeSettings(sv).find(L"LockWholeWindow=1") != std::wstring::npos);
        CHECK(SerializeSettings(sv).find(L"LockBounds=visible") != std::wstring::npos);
    }

    /* 全局启停 / 快速锁定热键校验：拒绝鼠标侧键，无主键时 mods 归零 */
    CHECK(ParseSettings(L"ToggleHotkeyMods=3\nToggleHotkeyVk=0\n").toggleHotkeyMods == 0);
    CHECK(ParseSettings(L"ToggleHotkeyMods=2\nToggleHotkeyVk=5\n").toggleHotkeyVk == 0); /* VK_XBUTTON1 拒收 */
    CHECK(ParseSettings(L"ToggleHotkeyMods=3\nToggleHotkeyVk=76\n").toggleHotkeyVk == 'L');
    CHECK(ParseSettings(L"QuickLockHotkeyMods=3\nQuickLockHotkeyVk=0\n").quickLockHotkeyMods == 0);
    CHECK(ParseSettings(L"QuickLockHotkeyMods=2\nQuickLockHotkeyVk=6\n").quickLockHotkeyVk == 0); /* VK_XBUTTON2 拒收 */
    CHECK(ParseSettings(L"QuickLockHotkeyMods=6\nQuickLockHotkeyVk=81\n").quickLockHotkeyVk == 'Q');
    CHECK(ParseSettings(L"ShowToast=0\nPlaySound=0\n").showToast == false);
    CHECK(ParseSettings(L"ShowToast=0\nPlaySound=0\n").playSound == false);
    CHECK(ParseSettings(L"ShowToast=bogus\nPlaySound=bogus\n").showToast == true);
    CHECK(ParseSettings(L"ShowToast=bogus\nPlaySound=bogus\n").playSound == true);
    CHECK(ParseSettings(L"ExactMatch=1").exactMatch == true);

    /* ExactMatch 精确 vs 包含匹配验证 */
    {
        std::vector<std::wstring> t = { L"crossfire" };
        CHECK(NameMatchesAny(L"crossfire_x64", t, false) == true);
        CHECK(NameMatchesAny(L"crossfire_x64", t, true)  == false);
        CHECK(NameMatchesAny(L"CrossFire",     t, true)  == true);
        std::vector<std::wstring> run = { L"crossfire_x64" };
        CHECK(EvaluateRef(true, t, run, L"chrome", false, false, 3, 0, false).state == UiState::Idle);
        CHECK(EvaluateRef(true, t, run, L"chrome", false, false, 3, 0, true).state  == UiState::TargetNotRunning);
    }
}

static void TestPollIntervalSetting()
{
    printf("- Settings poll intervals\n");

    /* 锁定范围：默认 VisibleFrame；兼容旧 LockWholeWindow=0/1 映射至 ClientArea/WholeWindow；空/非法保持默认 */
    CHECK(ParseSettings(L"").boundsMode == LockBoundsMode::VisibleFrame);
    CHECK(ParseSettings(L"Enabled=1\r\nKeywords=crossfire\r\n").boundsMode == LockBoundsMode::VisibleFrame);
    CHECK(ParseSettings(L"LockWholeWindow=1").boundsMode == LockBoundsMode::WholeWindow);
    CHECK(ParseSettings(L"LockWholeWindow=0").boundsMode == LockBoundsMode::ClientArea);
    CHECK(ParseSettings(L"LockWholeWindow=true").boundsMode == LockBoundsMode::WholeWindow);
    CHECK(ParseSettings(L"LockWholeWindow=no").boundsMode == LockBoundsMode::ClientArea);
    CHECK(ParseSettings(L"LockWholeWindow=").boundsMode == LockBoundsMode::VisibleFrame);      /* 空 -> 默认 */
    CHECK(ParseSettings(L"LockWholeWindow=乱写").boundsMode == LockBoundsMode::VisibleFrame);  /* 非法 -> 默认 */
    CHECK(ParseSettings(L"lockwholewindow=0").boundsMode == LockBoundsMode::ClientArea);       /* 键名不敏感 */

    /* 老配置文件里没有这两键 -> 用默认值，向后兼容 */
    CHECK(ParseSettings(L"").pollLockedMs == kPollLockedDef);
    CHECK(ParseSettings(L"").pollIdleMs == kPollIdleDef);
    CHECK(ParseSettings(L"Enabled=1\r\nKeywords=crossfire\r\n").pollLockedMs == kPollLockedDef);
    CHECK(ParseSettings(L"Enabled=1\r\nKeywords=crossfire\r\n").pollIdleMs == kPollIdleDef);

    /* 正常值原样接受 */
    CHECK(ParseSettings(L"PollLockedMs=25").pollLockedMs == 25);
    CHECK(ParseSettings(L"PollIdleMs=120").pollIdleMs == 120);
    CHECK(ParseSettings(L"PollLockedMs=60").pollLockedMs == 60);
    CHECK(ParseSettings(L"PollIdleMs=500").pollIdleMs == 500);

    /* 大小写不敏感（键名统一转小写后比较） */
    CHECK(ParseSettings(L"polllockedms=40").pollLockedMs == 40);
    CHECK(ParseSettings(L"POLLIDLEMS=300").pollIdleMs == 300);

    /* 过低 -> 提到下限（保证边沿检测不会漏采） */
    CHECK(ParseSettings(L"PollLockedMs=1").pollLockedMs == kPollLockedMin);
    CHECK(ParseSettings(L"PollLockedMs=5").pollLockedMs == kPollLockedMin);
    CHECK(ParseSettings(L"PollIdleMs=10").pollIdleMs == kPollIdleMin);

    /* 过高 -> 压到上限 */
    CHECK(ParseSettings(L"PollLockedMs=9999").pollLockedMs == kPollLockedMax);
    CHECK(ParseSettings(L"PollIdleMs=99999").pollIdleMs == kPollIdleMax);

    /* 非法 / 空 -> 默认值 */
    CHECK(ParseSettings(L"PollLockedMs=abc").pollLockedMs == kPollLockedDef);
    CHECK(ParseSettings(L"PollLockedMs=").pollLockedMs == kPollLockedDef);
    CHECK(ParseSettings(L"PollIdleMs=-1").pollIdleMs == kPollIdleDef);   /* 负号不是数字 */

    /* 键名大小写混合 + 前后空格 */
    CHECK(ParseSettings(L"  PollLockedMs = 50  ").pollLockedMs == 50);

    /* 序列化后能被解析回来 */
    Settings s;
    s.pollLockedMs = 40;
    s.pollIdleMs = 200;
    Settings r = ParseSettings(SerializeSettings(s));
    CHECK(r.pollLockedMs == 40);
    CHECK(r.pollIdleMs == 200);
}

/* 测试辅助：把常用参数打包传给核心热路径 EvaluateRef */
struct TestGuidanceCase {
    bool enabled = true;
    std::vector<std::wstring> targets, running;
    std::wstring foreground;
    bool hotkeyHeld = false;
    UINT hotkeyMods = MOD_CONTROL | MOD_ALT, hotkeyVk = 0;
};

static TestGuidanceCase MakeIn(bool enabled,
                               const std::vector<std::wstring>& targets,
                               const std::vector<std::wstring>& running,
                               const std::wstring& foreground,
                               bool hotkeyHeld = false,
                               UINT hotkeyMods = MOD_CONTROL | MOD_ALT,
                               UINT hotkeyVk   = 0)
{
    return { enabled, targets, running, foreground, hotkeyHeld, hotkeyMods, hotkeyVk };
}

static GuidanceOutput Evaluate(const TestGuidanceCase& in)
{
    return EvaluateRef(in.enabled, in.targets, in.running, in.foreground,
                       in.hotkeyHeld, false, in.hotkeyMods, in.hotkeyVk);
}

static void TestGuidanceStates()
{
    printf("- Guidance states\n");

    std::vector<std::wstring> cf;    cf.push_back(L"crossfire");
    std::vector<std::wstring> run;   run.push_back(L"crossfire");
    run.push_back(L"chrome");
    std::vector<std::wstring> none;

    /* Disabled */
    CHECK(Evaluate(MakeIn(false, cf, run, L"crossfire")).state == UiState::Disabled);

    /* NoTarget */
    CHECK(Evaluate(MakeIn(true, none, run, L"crossfire")).state == UiState::NoTarget);

    /* TargetNotRunning */
    {
        std::vector<std::wstring> run2; run2.push_back(L"chrome");
        CHECK(Evaluate(MakeIn(true, cf, run2, L"chrome")).state == UiState::TargetNotRunning);
    }

    /* Idle：目标在跑但不在前台 */
    CHECK(Evaluate(MakeIn(true, cf, run, L"chrome")).state == UiState::Idle);

    /* Locked */
    CHECK(Evaluate(MakeIn(true, cf, run, L"crossfire")).state == UiState::Locked);

    /* TempUnlock */
    CHECK(Evaluate(MakeIn(true, cf, run, L"crossfire", true)).state == UiState::TempUnlock);

    /* 前台就是目标，但运行列表是旧快照（用户"先开工具、后开游戏"）——
       前台进程本身就是"在运行"的最强证据，必须算在运行，否则永远停在"没在运行"。 */
    {
        std::vector<std::wstring> stale;          /* 列表还是工具启动那一刻扫的，没有 crossfire */
        CHECK(Evaluate(MakeIn(true, cf, stale, L"crossfire")).state == UiState::Locked);
        CHECK(Evaluate(MakeIn(true, cf, stale, L"CrossFire")).state == UiState::Locked);
        CHECK(Evaluate(MakeIn(true, cf, stale, L"crossfire", true)).state == UiState::TempUnlock);

        /* 反面：前台是别的程序、列表里也没有目标 -> 确实没在运行 */
        CHECK(Evaluate(MakeIn(true, cf, stale, L"chrome")).state == UiState::TargetNotRunning);
        /* 空前台（桌面前台 / 取不到）也不能误判为在运行 */
        CHECK(Evaluate(MakeIn(true, cf, stale, L"")).state == UiState::TargetNotRunning);
    }
}

static void TestGuidancePriority()
{
    printf("- Guidance priority\n");

    std::vector<std::wstring> cf;    cf.push_back(L"crossfire");
    std::vector<std::wstring> run;   run.push_back(L"crossfire");
    std::vector<std::wstring> none;

    /* 停用盖过一切 */
    CHECK(Evaluate(MakeIn(false, cf, run, L"crossfire", true)).state == UiState::Disabled);

    /* 没选目标盖过"前台正好匹配"—— 这是本次防呆的关键 */
    CHECK(Evaluate(MakeIn(true, none, run, L"crossfire")).state == UiState::NoTarget);

    /* 没选目标也盖过"按住热键" */
    CHECK(Evaluate(MakeIn(true, none, run, L"crossfire", true)).state == UiState::NoTarget);

    /* 选了但没运行 盖过 Idle */
    {
        std::vector<std::wstring> run2; run2.push_back(L"chrome");
        CHECK(Evaluate(MakeIn(true, cf, run2, L"chrome")).state == UiState::TargetNotRunning);
    }

    /* TempUnlock 排在 Locked 前 */
    CHECK(Evaluate(MakeIn(true, cf, run, L"crossfire", true)).state == UiState::TempUnlock);

    /* 多目标里只有第二个在运行 -> 算在运行 */
    {
        std::vector<std::wstring> two; two.push_back(L"cfhd"); two.push_back(L"crossfire");
        CHECK(Evaluate(MakeIn(true, two, run, L"crossfire")).state == UiState::Locked);
    }

    /* 目标名大小写不同 -> 算匹配 */
    {
        std::vector<std::wstring> up; up.push_back(L"CROSSFIRE");
        CHECK(Evaluate(MakeIn(true, up, run, L"crossfire")).state == UiState::Locked);
    }

    /* 热键未设置不影响锁定 */
    {
        GuidanceOutput g = Evaluate(MakeIn(true, cf, run, L"crossfire", false, 0, 0));
        CHECK(g.state == UiState::Locked);
    }
}

static void TestGuidanceText()
{
    printf("- Guidance text\n");

    std::vector<std::wstring> cf;    cf.push_back(L"crossfire");
    std::vector<std::wstring> none;
    std::vector<std::wstring> run;   run.push_back(L"chrome");

    /* NoTarget 必须有引导文案，且点名"添加程序文件" */
    {
        GuidanceOutput g = Evaluate(MakeIn(true, none, run, L"chrome"));
        CHECK(!g.text.empty());
        CHECK(!g.hint.empty());
        CHECK(g.hint.find(L"添加程序文件") != std::wstring::npos);
    }

    /* TargetNotRunning 文案里要出现目标名 */
    {
        GuidanceOutput g = Evaluate(MakeIn(true, cf, run, L"chrome"));
        CHECK(g.text.find(L"crossfire") != std::wstring::npos);
        CHECK(!g.hint.empty());
    }

    /* Locked 时没有引导文案 */
    {
        std::vector<std::wstring> run2; run2.push_back(L"crossfire");
        GuidanceOutput g = Evaluate(MakeIn(true, cf, run2, L"crossfire"));
        CHECK(g.hint.empty());
    }
}

static void TestRiskyHotkey()
{
    printf("- IsRiskyHotkey\n");

    CHECK(IsRiskyHotkey(0, VK_ESCAPE));                      /* 单键 Esc -> 危险 */
    CHECK(IsRiskyHotkey(0, VK_F8));                          /* 单键 F8   -> 危险 */
    CHECK(!IsRiskyHotkey(0, VK_XBUTTON1));                   /* 鼠标后退键 -> 安全 */
    CHECK(!IsRiskyHotkey(0, VK_XBUTTON2));                   /* 鼠标前进键 -> 安全 */
    CHECK(!IsRiskyHotkey(MOD_CONTROL, VK_XBUTTON1));         /* 修饰键+侧键 -> 安全 */
    CHECK(!IsRiskyHotkey(MOD_CONTROL | MOD_ALT, 0));         /* 纯修饰键   -> 安全 */
    CHECK(!IsRiskyHotkey(MOD_CONTROL, VK_F8));               /* Ctrl+F8   -> 安全 */
    CHECK(!IsRiskyHotkey(0, 0));                             /* 未设置     -> 安全 */
}

static void TestSettingsOverflowAndWarnHotkey()
{
    printf("- Bug regressions (overflow, hotkey validation, capture init, guidance substring)\n");

    /* 1) UINT_MAX 与 UINT_MAX+1 精确边界 + 溢出不回绕 */
    Settings s = ParseSettings(
        L"PollLockedMs=4294967346\n"   /* 2^32 + 50：必须回落默认 */
        L"PollIdleMs=4294967296\n"     /* UINT_MAX + 1：必须回落默认 */
        L"HoldMs=4294967295\n"         /* 恰好 UINT_MAX：ClampValue 钳到上限 kHoldMax */
        L"HotkeyMods=4294967297\n"
        L"HotkeyVk=99999999999\n");
    CHECK(s.pollLockedMs == kPollLockedDef);
    CHECK(s.pollIdleMs   == kPollIdleDef);
    CHECK(s.holdMs       == kHoldMax);
    CHECK(s.hotkeyMods   == (MOD_CONTROL | MOD_ALT));
    CHECK(s.hotkeyVk     == 0);

    /* 2) 非法 HotkeyMods(高位=16) / HotkeyVk(>=256 或左/中/右键) 拦截，且 IsHotkeyDown 不返回 true */
    Settings sBad = ParseSettings(L"HotkeyMods=16\nHotkeyVk=300\n");
    CHECK(sBad.hotkeyMods == (MOD_CONTROL | MOD_ALT));
    CHECK(sBad.hotkeyVk   == 0);
    CHECK(ParseSettings(L"HotkeyVk=1\n").hotkeyVk == 0);   /* VK_LBUTTON 非法 */
    CHECK(!IsHotkeyDown(16u, 0u));                         /* 回归：此前永久返回 true */
    CHECK(!IsHotkeyDown(0u, 300u));

    /* 3) HoldMs=0 / PollLockedMs=0 / PollIdleMs=0 回落默认值 */
    Settings sZero = ParseSettings(L"HoldMs=0\nPollLockedMs=0\nPollIdleMs=0\n");
    CHECK(sZero.holdMs == kHoldDef);
    CHECK(sZero.pollLockedMs == kPollLockedDef);
    CHECK(sZero.pollIdleMs == kPollIdleDef);

    /* 4) HotkeyCapture::Start(initialDown)：启动瞬间按着的 Space/Enter 必须被忽略直至松开 */
    {
        HotkeyCapture cap;
        bool k[256]; ClearKeys(k);
        k[VK_SPACE] = true;
        cap.Start(k);
        UINT m = 0, v = 0;
        CHECK(!cap.Tick(k, m, v));             /* 仍按着激活键 -> 忽略 */
        CHECK(cap.Active());
        ClearKeys(k);
        CHECK(!cap.Tick(k, m, v));             /* 松开激活键 -> 不提交，继续等真正热键 */
        CHECK(cap.Active());
        k[VK_CONTROL] = true;
        k[VK_XBUTTON1] = true;
        CHECK(!cap.Tick(k, m, v));             /* Ctrl + 鼠标后退键 */
        ClearKeys(k);
        CHECK(cap.Tick(k, m, v));
        CHECK(m == MOD_CONTROL && v == VK_XBUTTON1);
        CHECK(!cap.Active());
        /* 未 Start 时 Tick 恒返回 false；右键/中键忽略 */
        CHECK(!cap.Tick(k, m, v));
        cap.Start();
        k[VK_RBUTTON] = true; k[VK_MBUTTON] = true;
        CHECK(!cap.Tick(k, m, v));
        ClearKeys(k);
        CHECK(!cap.Tick(k, m, v));
        CHECK(cap.Active());
    }

    /* 5) Guidance：running 子串匹配 + unlockLatched + 多目标拼接 + warnHotkey */
    std::vector<std::wstring> cf = { L"crossfire" };
    std::vector<std::wstring> runSub = { L"crossfire_x64", L"chrome" };
    {
        /* 回归 Bug #5：crossfire_x64 切后台后必须是 Idle，不能误报 TargetNotRunning */
        GuidanceOutput g = EvaluateRef(true, cf, runSub, L"chrome", false, false, MOD_CONTROL | MOD_ALT, 0);
        CHECK(g.state == UiState::Idle);
        CHECK(g.warnHotkey == false);
    }
    {
        /* unlockLatched 分支 + warnHotkey */
        GuidanceOutput g = EvaluateRef(true, cf, runSub, L"crossfire_x64", true, true, 0, VK_F8);
        CHECK(g.state == UiState::TempUnlock);
        CHECK(g.warnHotkey == true);
        CHECK(!g.hint.empty());
    }
    {
        /* 2 个与 3 个未运行目标拼接 */
        std::vector<std::wstring> t2 = { L"cf", L"cs" };
        std::vector<std::wstring> t3 = { L"cf", L"cs", L"val" };
        std::vector<std::wstring> r0 = { L"chrome" };
        CHECK(EvaluateRef(true, t2, r0, L"chrome", false, false, 0, 0).text.find(L"cf、cs") != std::wstring::npos);
        CHECK(EvaluateRef(true, t3, r0, L"chrome", false, false, 0, 0).text.find(L"cf、cs等") != std::wstring::npos);
        CHECK(EvaluateRef(false, cf, runSub, L"chrome", false, false, 0, VK_ESCAPE).warnHotkey == true);
    }
}

static void TestUiStateLogic()
{
    printf("- UI layout, hit-test, stepper, focus & scroll\n");

    /* 1) StepAdjust：正常/Shift/边界/dir==0/lo>hi/下溢/上溢 */
    CHECK(StepAdjust(10, +1, 5, 10, false, 10, 100) == 15);
    CHECK(StepAdjust(10, +1, 5, 10, true,  10, 100) == 20);
    CHECK(StepAdjust(10, -1, 5, 10, false, 10, 100) == 10);
    CHECK(StepAdjust(98, +1, 5, 10, false, 10, 100) == 100);
    CHECK(StepAdjust(5,  -1, 50, 200, false, 1, 3000) == 1);
    CHECK(StepAdjust(0xFFFFFFFEu, +1, 10, 50, false, 1, 0xFFFFFFFFu) == 0xFFFFFFFFu);
    CHECK(StepAdjust(50, 0, 5, 10, false, 10, 100) == 50);
    CHECK(StepAdjust(5,  0, 5, 10, false, 10, 100) == 10);
    CHECK(StepAdjust(50, +1, 5, 10, false, 100, 10) == 50); /* lo > hi 原样返回 */

    /* 2) StepHoldMs（整十吸附：1 -> 10 -> 20 ... -> 100 -> 150，绝不出现 11/21/101） */
    CHECK(StepHoldMs(1,   +1, false, 1, 3000) == 10);
    CHECK(StepHoldMs(10,  +1, false, 1, 3000) == 20);
    CHECK(StepHoldMs(10,  -1, false, 1, 3000) == 1);
    CHECK(StepHoldMs(90,  +1, false, 1, 3000) == 100);
    CHECK(StepHoldMs(100, +1, false, 1, 3000) == 150);
    CHECK(StepHoldMs(100, -1, false, 1, 3000) == 90);
    CHECK(StepHoldMs(1,   +1, true,  1, 3000) == 50);
    CHECK(StepHoldMs(400, +1, true,  1, 3000) == 600);

    /* 3) ClampScroll */
    CHECK(ClampScroll(50.0f, 100.0f, 200.0f) == 0.0f);
    CHECK(ClampScroll(-20.0f, 400.0f, 200.0f) == 0.0f);
    CHECK(ClampScroll(250.0f, 400.0f, 200.0f) == 200.0f);
    CHECK(ClampScroll(80.0f, 400.0f, 200.0f) == 80.0f);

    /* 4) 最小宽 320 不重叠 & 垂直拉伸列表自适应 */
    UiLayout narrowLay = ComputeLayout(320.0f, 460.0f, true, true, 12);
    CHECK(narrowLay.btnRefresh.r < narrowLay.btnAddFile.l);
    CHECK(narrowLay.btnAddFile.r < narrowLay.btnClear.l);
    CHECK(narrowLay.listCard.b   < narrowLay.btnRefresh.t);

    UiLayout tallLay = ComputeLayout(440.0f, 700.0f, true, false, 12);
    UiLayout shortLay = ComputeLayout(440.0f, 460.0f, true, false, 12);
    CHECK(tallLay.listViewport.Height() - shortLay.listViewport.Height() > 239.0f);
    CHECK(tallLay.listViewport.Height() - shortLay.listViewport.Height() < 241.0f);

    /* 5) HitTestLayout：列表滚动/空列表/底部空白 & 设置页滚动/视口外裁剪 */
    int row = 99;
    CHECK(HitTestLayout(shortLay, ActiveTab::Lock,
                        shortLay.listViewport.l + 20.0f, shortLay.listViewport.t + 10.0f,
                        80.0f, 0.0f, 12, row) == ControlId::ProcRow && row == 2);
    CHECK(HitTestLayout(shortLay, ActiveTab::Lock,
                        shortLay.listViewport.l + 20.0f, shortLay.listViewport.t + 10.0f,
                        0.0f, 0.0f, 0, row) == ControlId::None && row == -1);
    CHECK(HitTestLayout(shortLay, ActiveTab::Lock,
                        shortLay.listViewport.l + 20.0f, shortLay.listViewport.t + 100.0f,
                        0.0f, 0.0f, 1, row) == ControlId::None && row == -1);

    UiLayout setLay = ComputeLayout(440.0f, 460.0f, false, true, 0);
    const float sc = EnsureSettingsControlVisible(setLay, ControlId::StepPollIdlePlus, 0.0f);
    CHECK(sc > 0.0f);
    /* 滚动后 hotkeyBtn 已滚出 settingsViewport 上沿，点击顶部不能命中 hotkeyBtn */
    CHECK(HitTestLayout(setLay, ActiveTab::Settings,
                        setLay.hotkeyBtn.l + 10.0f, 20.0f,
                        0.0f, sc, 0, row) != ControlId::HotkeyBtn);
    /* 滚动后底部的 stepPollIdle 滚进视口，可准确命中 */
    const float pollScreenY = setLay.stepPollIdle.plus.t - sc + 5.0f;
    CHECK(HitTestLayout(setLay, ActiveTab::Settings,
                        setLay.stepPollIdle.plus.l + 5.0f, pollScreenY,
                        0.0f, sc, 0, row) == ControlId::StepPollIdlePlus);
    CHECK(HitTestStepperBox(setLay, ActiveTab::Settings,
                            setLay.stepPollIdle.value.l + 10.0f, pollScreenY, sc)
          == ControlId::StepPollIdlePlus);
    CHECK(HitTestLayout(setLay, ActiveTab::Settings,
                        setLay.behaviorRows[4].l + 20.0f, setLay.behaviorRows[4].t - sc + 10.0f,
                        0.0f, sc, 0, row) == ControlId::SwCloseToTray);

    /* 5b) SearchBox / SearchClear / Theme 分段命中 */
    CHECK(HitTestLayout(shortLay, ActiveTab::Lock,
                        shortLay.searchBox.l + 20.0f, shortLay.searchBox.t + 10.0f,
                        0.0f, 0.0f, 12, row, false) == ControlId::SearchBox);
    CHECK(HitTestLayout(shortLay, ActiveTab::Lock,
                        shortLay.searchClear.l + 5.0f, shortLay.searchClear.t + 5.0f,
                        0.0f, 0.0f, 12, row, true) == ControlId::SearchClear);
    CHECK(HitTestLayout(shortLay, ActiveTab::Lock,
                        shortLay.searchClear.l + 5.0f, shortLay.searchClear.t + 5.0f,
                        0.0f, 0.0f, 12, row, false) == ControlId::SearchBox);

    UiLayout defSetLay = ComputeLayout(ui_geom::kWinWidth, ui_geom::kWinDefHeight, false, true, 0);
    /* 设置页新增快速锁定 + 提示/提示音开关后：布局严格递增且滚动条与自动滚入视野正常工作 */
    CHECK(defSetLay.rowToggleHotkey.b <= defSetLay.rowQuickLockHotkey.t);
    CHECK(defSetLay.behaviorRows[4].b <= defSetLay.behaviorRows[5].t);
    CHECK(defSetLay.behaviorRows[5].b <= defSetLay.behaviorRows[6].t);
    CHECK(defSetLay.cardBehavior.b < defSetLay.cardPoll.t);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.quickLockHotkeyBtn.l + 10.0f, defSetLay.quickLockHotkeyBtn.t + 10.0f,
                        0.0f, 0.0f, 0, row, false, false, false) == ControlId::QuickLockHotkeyBtn);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.quickLockHotkeyClear.l + 5.0f, defSetLay.quickLockHotkeyClear.t + 5.0f,
                        0.0f, 0.0f, 0, row, false, false, true) == ControlId::QuickLockHotkeyClear);
    const float scToast = EnsureSettingsControlVisible(defSetLay, ControlId::SwPlaySound, 0.0f);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.behaviorRows[5].l + 20.0f, defSetLay.behaviorRows[5].t - scToast + 10.0f,
                        0.0f, scToast, 0, row) == ControlId::SwShowToast);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.behaviorRows[6].l + 20.0f, defSetLay.behaviorRows[6].t - scToast + 10.0f,
                        0.0f, scToast, 0, row) == ControlId::SwPlaySound);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::ToggleHotkeyBtn, false, false, false) == ControlId::QuickLockHotkeyBtn);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::QuickLockHotkeyBtn, false, false, false) == ControlId::ThemeDark);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::SwCloseToTray, false, false, false) == ControlId::SwShowToast);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::SwShowToast, false, false, false) == ControlId::SwPlaySound);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::SwPlaySound, false, false, false) == ControlId::StepPollLockMinus);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.themeBtns[0].l + 5.0f, defSetLay.themeBtns[0].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::ThemeDark);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.themeBtns[1].l + 5.0f, defSetLay.themeBtns[1].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::ThemeLight);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.themeBtns[2].l + 5.0f, defSetLay.themeBtns[2].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::ThemeSystem);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.langBtns[0].l + 5.0f, defSetLay.langBtns[0].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::LangZh);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.langBtns[1].l + 5.0f, defSetLay.langBtns[1].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::LangEn);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.boundsBtns[0].l + 5.0f, defSetLay.boundsBtns[0].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::BoundsVisible);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.boundsBtns[1].l + 5.0f, defSetLay.boundsBtns[1].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::BoundsWhole);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.boundsBtns[2].l + 5.0f, defSetLay.boundsBtns[2].t + 5.0f,
                        0.0f, 0.0f, 0, row) == ControlId::BoundsClient);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.toggleHotkeyBtn.l + 10.0f, defSetLay.toggleHotkeyBtn.t + 10.0f,
                        0.0f, 0.0f, 0, row, false, false) == ControlId::ToggleHotkeyBtn);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.toggleHotkeyClear.l + 5.0f, defSetLay.toggleHotkeyClear.t + 5.0f,
                        0.0f, 0.0f, 0, row, false, true) == ControlId::ToggleHotkeyClear);
    CHECK(HitTestLayout(defSetLay, ActiveTab::Settings,
                        defSetLay.behaviorRows[0].l + 20.0f, defSetLay.behaviorRows[0].t + 10.0f,
                        0.0f, 0.0f, 0, row) == ControlId::SwExactMatch);

    /* 5c) PID 复用防护策略单测 */
    CHECK(ShouldRefreshPidCache(false, false, false, 0)     == true);   /* 未知 PID 必刷 */
    CHECK(ShouldRefreshPidCache(true,  true,  false, 500)   == false);  /* 刚刷过且老窗口命中缓存 */
    CHECK(ShouldRefreshPidCache(true,  false, false, 2500)  == true);   /* 新窗口且距上次 >=2s：防 PID 复用 */
    CHECK(ShouldRefreshPidCache(true,  true,  true,  100)   == true);   /* HWND 绑定的 PID 变更必刷 */
    CHECK(ShouldRefreshPidCache(true,  true,  false, 31000) == true);   /* 超过 30s TTL 刷新 */

    /* 5d) 数学证明：Apple 三段式严格 G2 连续曲率 κ(0) ≡ 0 且 κ(1) ≡ 1/r */
    {
        bool g2Ok = true;
        const float radii[]  = { 6.0f, 10.0f, 16.0f, 24.0f };
        const float smooth[] = { 0.2f, 0.4f, 0.6f, 0.65f, 0.72f };
        for (float r : radii) {
            for (float sm : smooth) {
                AppleG2Corner c = ComputeAppleG2Corner(r, sm, 100.0f);
                if (c.isExactArc) { g2Ok = false; break; }
                /* P0=(-p,0), P1=(x1,0), P2=(x2,0), P3=(p3x,p3y) */
                const double x0 = -c.p, y0 = 0.0;
                const double x1 = c.x1, y1 = 0.0;
                const double x2 = c.x2, y2 = 0.0;
                const double x3 = c.p3x, y3 = c.p3y;
                if (!(x0 < x1 && x1 < x2 && x2 < x3)) { g2Ok = false; break; }

                /* κ(0) = (2/3) * ((P1-P0) x (P2-P1)) / |P1-P0|^3 必须严格为 0 */
                const double d0x = x1 - x0, d0y = y1 - y0;
                const double d1x = x2 - x1, d1y = y2 - y1;
                const double d2x = x3 - x2, d2y = y3 - y2;
                const double k0 = (2.0 / 3.0) * (d0x * d1y - d0y * d1x) / pow(hypot(d0x, d0y), 3.0);
                /* κ(1) = (2/3) * ((P2-P1) x (P3-P2)) / |P3-P2|^3 必须严格等于 1/r */
                const double k1 = (2.0 / 3.0) * (d1x * d2y - d1y * d2x) / pow(hypot(d2x, d2y), 3.0);
                if (fabs(k0) > 1e-6 || fabs(k1 - 1.0 / (double)r) > 1e-4) { g2Ok = false; break; }
            }
        }
        /* halfMin == r 时自动退化为精确圆弧不产生自交 */
        CHECK(ComputeAppleG2Corner(16.0f, 0.65f, 16.0f).isExactArc == true);
        CHECK(g2Ok);
    }

    /* 6) 键盘焦点（含 SearchBox、ProcList、Theme、Settings 全循环、自动滚入视野） */
    CHECK(NextFocusControl(ActiveTab::Lock, ControlId::MasterSwitch, false, false, true)  == ControlId::SearchBox);
    CHECK(NextFocusControl(ActiveTab::Lock, ControlId::SearchBox,    false, false, true)  == ControlId::ProcList);
    CHECK(NextFocusControl(ActiveTab::Lock, ControlId::SearchBox,    false, false, false) == ControlId::BtnRefresh);
    CHECK(NextFocusControl(ActiveTab::Lock, ControlId::BtnAddFile,   false, false, true)  == ControlId::TabLock);
    CHECK(NextFocusControl(ActiveTab::Lock, ControlId::BtnAddFile,   false, true,  true)  == ControlId::BtnClear);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::None,     false, false, false) == ControlId::TabLock);
    CHECK(NextFocusControl(ActiveTab::Settings, ControlId::StepPollIdlePlus, false, false, false) == ControlId::TabLock);
    CHECK(IsStepperControl(ControlId::StepHoldMinus) && IsStepperControl(ControlId::StepPollIdlePlus));
    CHECK(!IsStepperControl(ControlId::HotkeyBtn) && !IsStepperControl(ControlId::SwAutoStart));
    CHECK(EnsureSettingsControlVisible(setLay, ControlId::StepPollIdlePlus, 0.0f) > 0.0f);
    CHECK(EnsureRowVisible(shortLay, 10, 0.0f) > 0.0f);

    /* 7) 进程列表已勾选置顶 + 大小写不敏感搜索过滤 */
    {
        std::vector<RowFilterItem> items = {
            { L"chrome",    L"Google Chrome", false, true  },
            { L"crossfire", L"未运行",         true,  false },
            { L"notepad",   L"记事本",         true,  true  },
            { L"steam",     L"Steam Client",  false, true  }
        };
        auto all = FilterAndOrderRows(items, L"");
        CHECK(all.size() == 4);
        CHECK(all[0] == 2); /* 已选运行中置顶 (notepad) */
        CHECK(all[1] == 1); /* 已选未运行次之 (crossfire) */
        CHECK(all[2] == 0); /* 未选运行中按原序 (chrome) */
        CHECK(all[3] == 3); /* (steam) */

        auto byName = FilterAndOrderRows(items, L"FIRE");
        CHECK(byName.size() == 1 && byName[0] == 1);
        auto byTitle = FilterAndOrderRows(items, L"记事");
        CHECK(byTitle.size() == 1 && byTitle[0] == 2);
        auto empty = FilterAndOrderRows(items, L"zzz_no_match");
        CHECK(empty.empty());
    }
}

/* --------------------------------------------------------------------------
 *  性质化 / 不变量测试（Property-Based Testing）
 *  用确定性伪随机生成器跑 10,000+ 组随机序列，验证未写明的数学不变量；
 *  只要出现一个反例立刻报错并打印最小状态，要么证明成立要么抓出反例。
 * -------------------------------------------------------------------------- */
static void TestPropertyInvariants()
{
    printf("- Property-based invariants (10,000+ randomized trials)\n");

    uint32_t rng = 0xC0FFEE42u;
    auto nextRng = [&rng]() -> uint32_t {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };

    /* Property 1: UnlockSwitch 不变量（5,000 步含 32-bit 时间回绕） */
    {
        UnlockSwitch sw;
        DWORD now = 0xFFFFF800u;
        bool ok = true;
        for (int i = 0; i < 5000; ++i) {
            if ((i % 250) == 0) sw.SetHoldMs(1u + (nextRng() % 3000u));
            const bool hot  = (nextRng() & 1u) != 0;
            const bool left = (nextRng() & 3u) == 0;
            const bool fg   = (nextRng() % 5u) != 0;
            const bool inW  = (nextRng() & 1u) != 0;
            now += 1u + (nextRng() % 600u);
            const bool unlocked = sw.Update(hot, left, fg, inW, now);

            /* 不变量 A: 非目标前台 => 必不解锁且不粘住 */
            if (!fg && (unlocked || sw.Unlocked() || sw.Latched())) { ok = false; break; }
            /* 不变量 B: Latched => 必为 Unlocked；返回值 == Unlocked()；ActivelyHeld == Unlocked && !Latched */
            if (sw.Latched() && !sw.Unlocked()) { ok = false; break; }
            if (unlocked != sw.Unlocked()) { ok = false; break; }
            if (sw.ActivelyHeld() != (sw.Unlocked() && !sw.Latched())) { ok = false; break; }
        }
        CHECK(ok);
    }

    /* Property 2: HotkeyCapture 初始按键隔离 & 永不录左/中/右键（2,000 轮） */
    {
        bool ok = true;
        for (int t = 0; t < 2000; ++t) {
            bool init[256]; ClearKeys(init);
            int initVk = 1 + (int)(nextRng() % 254u);
            init[initVk] = true;

            HotkeyCapture cap;
            cap.Start(init);
            UINT om = 0, ov = 0;
            /* 只保持或松开初始键绝不能完成录制 */
            if (cap.Tick(init, om, ov)) { ok = false; break; }
            bool empty[256]; ClearKeys(empty);
            if (cap.Tick(empty, om, ov)) { ok = false; break; }

            /* 随机按 1~2 个键再松开 */
            bool press[256]; ClearKeys(press);
            int vk1 = 1 + (int)(nextRng() % 254u);
            press[vk1] = true;
            cap.Tick(press, om, ov);
            if (cap.Tick(empty, om, ov)) {
                if (cap.Active()) { ok = false; break; }
                if (om == 0 && ov == 0) { ok = false; break; }
                if (ov == VK_LBUTTON || ov == VK_RBUTTON || ov == VK_MBUTTON) { ok = false; break; }
                if ((om & ~kValidHotkeyMods) != 0) { ok = false; break; }
            }
        }
        CHECK(ok);
    }

    /* Property 3: Settings 往返不动点 + 模糊解析永不产非法值（1,000 轮） */
    {
        bool ok = true;
        for (int t = 0; t < 1000; ++t) {
            Settings a;
            a.enabled           = (nextRng() & 1u) != 0;
            a.keywords.clear();
            int nkw = (int)(nextRng() % 4u);
            for (int k = 0; k < nkw; ++k) a.keywords.push_back(L"game_" + std::to_wstring(k));
            a.hotkeyMods        = nextRng() & kValidHotkeyMods;
            UINT vk             = nextRng() % 256u;
            a.hotkeyVk          = IsValidHotkeyVk(vk) ? vk : 0u;
            a.rememberSelection = (nextRng() & 1u) != 0;
            a.autoStart         = (nextRng() & 1u) != 0;
            a.startMinimized    = (nextRng() & 1u) != 0;
            a.closeToTray       = (nextRng() & 1u) != 0;
            a.boundsMode        = static_cast<LockBoundsMode>(nextRng() % 3u);
            UINT tvk            = nextRng() % 256u;
            a.toggleHotkeyVk    = (tvk != 0 && IsValidGlobalToggleVk(tvk)) ? tvk : 0u;
            a.toggleHotkeyMods  = a.toggleHotkeyVk ? (nextRng() & kValidHotkeyMods) : 0u;
            UINT qvk            = nextRng() % 256u;
            a.quickLockHotkeyVk   = (qvk != 0 && IsValidGlobalToggleVk(qvk)) ? qvk : 0u;
            a.quickLockHotkeyMods = a.quickLockHotkeyVk ? (nextRng() & kValidHotkeyMods) : 0u;
            a.showToast         = (nextRng() & 1u) != 0;
            a.playSound         = (nextRng() & 1u) != 0;
            a.exactMatch        = (nextRng() & 1u) != 0;
            a.holdMs            = kHoldMin + (nextRng() % (kHoldMax - kHoldMin + 1u));
            a.pollLockedMs      = kPollLockedMin + (nextRng() % (kPollLockedMax - kPollLockedMin + 1u));
            a.pollIdleMs        = kPollIdleMin + (nextRng() % (kPollIdleMax - kPollIdleMin + 1u));
            a.theme             = static_cast<ThemeMode>(nextRng() % 3u);

            Settings b = ParseSettings(SerializeSettings(a));
            if (b.enabled != a.enabled || b.keywords != a.keywords ||
                b.hotkeyMods != a.hotkeyMods || b.hotkeyVk != a.hotkeyVk ||
                b.toggleHotkeyMods != a.toggleHotkeyMods || b.toggleHotkeyVk != a.toggleHotkeyVk ||
                b.quickLockHotkeyMods != a.quickLockHotkeyMods || b.quickLockHotkeyVk != a.quickLockHotkeyVk ||
                b.showToast != a.showToast || b.playSound != a.playSound ||
                b.exactMatch != a.exactMatch ||
                b.rememberSelection != a.rememberSelection || b.autoStart != a.autoStart ||
                b.startMinimized != a.startMinimized || b.closeToTray != a.closeToTray ||
                b.boundsMode != a.boundsMode ||
                b.holdMs != a.holdMs ||
                b.pollLockedMs != a.pollLockedMs || b.pollIdleMs != a.pollIdleMs ||
                b.theme != a.theme) {
                ok = false; break;
            }
        }
        CHECK(ok);

        /* 模糊垃圾输入：任何解析结果都必须满足全局合法范围不变量 */
        bool fuzzOk = true;
        const wchar_t* keys[] = { L"HoldMs", L"PollLockedMs", L"PollIdleMs", L"HotkeyMods", L"HotkeyVk", L"Enabled" };
        for (int t = 0; t < 1000; ++t) {
            std::wstring ini;
            for (int l = 0; l < 4; ++l) {
                ini += keys[nextRng() % 6u];
                ini += L"=";
                int len = (int)(nextRng() % 18u);
                for (int c = 0; c < len; ++c) ini += (wchar_t)(L'0' + (nextRng() % 12u));
                ini += L"\n";
            }
            Settings s = ParseSettings(ini);
            if (s.holdMs < kHoldMin || s.holdMs > kHoldMax ||
                s.pollLockedMs < kPollLockedMin || s.pollLockedMs > kPollLockedMax ||
                s.pollIdleMs < kPollIdleMin || s.pollIdleMs > kPollIdleMax ||
                !IsValidHotkeyMods(s.hotkeyMods) || !IsValidHotkeyVk(s.hotkeyVk)) {
                fuzzOk = false; break;
            }
        }
        CHECK(fuzzOk);
    }

    /* Property 4: StepAdjust & StepHoldMs 单调性、边界性与无溢出（5,000 轮） */
    {
        bool ok = true;
        for (int t = 0; t < 5000; ++t) {
            uint32_t cur = nextRng() % 4000u;
            bool sh = (nextRng() & 1u) != 0;
            uint32_t up = StepHoldMs(cur, +1, sh, kHoldMin, kHoldMax);
            uint32_t dn = StepHoldMs(cur, -1, sh, kHoldMin, kHoldMax);
            if (up < kHoldMin || up > kHoldMax || dn < kHoldMin || dn > kHoldMax) { ok = false; break; }
            if (cur >= kHoldMin && cur <= kHoldMax && (up < cur || dn > cur)) { ok = false; break; }
            if (cur < kHoldMax && up == cur) { ok = false; break; }
            if (cur > kHoldMin && dn == cur) { ok = false; break; }
        }
        CHECK(ok);
    }

    /* Property 5: ComputeLayout 几何不重叠 & 命中一致性（覆盖全部尺寸/状态组合） */
    {
        bool ok = true;
        const float widths[]  = { 320.0f, 380.0f, 440.0f, 640.0f };
        const float heights[] = { 360.0f, 460.0f, 586.0f, 900.0f };
        for (float w : widths) {
            for (float h : heights) {
                for (int hint = 0; hint <= 1; ++hint) {
                    for (int risky = 0; risky <= 1; ++risky) {
                        UiLayout lay = ComputeLayout(w, h, hint != 0, risky != 0, 15);
                        if (!(lay.segTrack.b < lay.heroCard.t &&
                              lay.heroCard.b < lay.listCard.t &&
                              lay.searchBox.b < lay.listViewport.t &&
                              lay.listCard.b < lay.btnRefresh.t &&
                              lay.btnRefresh.r < lay.btnAddFile.l &&
                              lay.btnAddFile.r < lay.btnClear.l &&
                              lay.cardHotkey.b < lay.cardBehavior.t &&
                              lay.rowTheme.b <= lay.behaviorRows[0].t &&
                              lay.cardBehavior.b < lay.cardPoll.t)) {
                            ok = false; break;
                        }
                        int row = -1;
                        if (HitTestLayout(lay, ActiveTab::Lock,
                                          (lay.masterSwitch.l + lay.masterSwitch.r) * 0.5f,
                                          (lay.masterSwitch.t + lay.masterSwitch.b) * 0.5f,
                                          0.0f, 0.0f, 15, row) != ControlId::MasterSwitch) {
                            ok = false; break;
                        }
                        /* 视口外点击绝不命中设置页控件 */
                        if (HitTestLayout(lay, ActiveTab::Settings, 100.0f, 5.0f,
                                          0.0f, 0.0f, 0, row) != ControlId::None) {
                            ok = false; break;
                        }
                    }
                }
            }
        }
        CHECK(ok);
    }

    /* Property 6: FilterAndOrderRows 置顶单调不变量（1,000 轮随机列表与查询） */
    {
        bool ok = true;
        const wchar_t* queries[] = { L"", L"g", L"APP", L"title", L"1", L"nomatch" };
        for (int t = 0; t < 1000; ++t) {
            size_t n = 1u + (nextRng() % 20u);
            std::vector<RowFilterItem> items(n);
            for (size_t i = 0; i < n; ++i) {
                items[i].name    = (nextRng() & 1u ? L"game_" : L"app_") + std::to_wstring(i);
                items[i].title   = L"Title " + std::to_wstring(nextRng() % 5u);
                items[i].checked = (nextRng() & 1u) != 0;
                items[i].running = (nextRng() % 3u) != 0;
            }
            const std::wstring q = queries[nextRng() % 6u];
            auto order = FilterAndOrderRows(items, q);

            auto tierOf = [&](size_t idx) -> int {
                if (items[idx].checked && items[idx].running)  return 0;
                if (items[idx].checked && !items[idx].running) return 1;
                return 2;
            };
            std::vector<bool> seen(n, false);
            int maxTier = -1;
            for (size_t idx : order) {
                if (idx >= n || seen[idx]) { ok = false; break; }
                seen[idx] = true;
                int tier = tierOf(idx);
                if (tier < maxTier) { ok = false; break; }
                maxTier = tier;
            }
            if (q.empty() && order.size() != n) ok = false;
            if (!ok) break;
        }
        CHECK(ok);
    }

    /* Property 7: StepSpring 有限步收敛至严格等于目标（含中途反向打断，保证静止 0Hz） */
    {
        bool springOk = true;
        for (int t = 0; t < 500; ++t) {
            SpringValue sv;
            sv.pos = (float)(nextRng() % 300u) / 100.0f;
            sv.vel = ((float)(nextRng() % 200u) - 100.0f) / 10.0f;
            float tgt = (float)(nextRng() % 3u);
            float omega = 16.0f + (float)(nextRng() % 12u);
            float zeta  = 0.85f + (float)(nextRng() % 20u) / 100.0f;
            bool running = true;
            for (int step = 0; step < 400; ++step) {
                if (step == 15) tgt = (tgt > 0.5f) ? 0.0f : 1.0f; /* 模拟中途反向打断 */
                running = StepSpring(sv, tgt, 0.008f, omega, zeta, 0.001f);
                if (sv.pos != sv.pos || sv.vel != sv.vel) { springOk = false; break; }
                if (!running) break;
            }
            if (!springOk || running || sv.pos != tgt || sv.vel != 0.0f) { springOk = false; break; }
        }
        CHECK(springOk);
    }

    /* 回归：Windows Explorer\StartupApproved\Run 二进制禁用标记（任务管理器 / HiBit） */
    {
        const uint8_t enabled2[12]  = { 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        const uint8_t enabled6[12]  = { 0x06, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        const uint8_t hibitDis[12]  = { 0x03, 0, 0, 0, 0x48, 0x69, 0x42, 0x69, 0x74, 0x48, 0xD4, 0x01 };
        const uint8_t oddDis1[12]   = { 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        const uint8_t oddDis7[12]   = { 0x07, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        const uint8_t shortBuf[2]   = { 0x03, 0x00 };
        CHECK( IsStartupApprovedEnabled(nullptr, 0));
        CHECK( IsStartupApprovedEnabled(shortBuf, sizeof(shortBuf)));
        CHECK( IsStartupApprovedEnabled(enabled2, sizeof(enabled2)));
        CHECK( IsStartupApprovedEnabled(enabled6, sizeof(enabled6)));
        CHECK(!IsStartupApprovedEnabled(hibitDis, sizeof(hibitDis)));
        CHECK(!IsStartupApprovedEnabled(oddDis1,  sizeof(oddDis1)));
        CHECK(!IsStartupApprovedEnabled(oddDis7,  sizeof(oddDis7)));
    }

    /* 双语 i18n（简中 / 英文）解析、持久化、热键名、引导文案与焦点遍历 */
    {
        CHECK(ParseSettings(L"Language=en\n").lang    == LangMode::EnUS);
        CHECK(ParseSettings(L"Language=en-US\n").lang == LangMode::EnUS);
        CHECK(ParseSettings(L"Lang=1\n").lang         == LangMode::EnUS);
        CHECK(ParseSettings(L"Language=zh\n").lang    == LangMode::ZhCN);
        CHECK(ParseSettings(L"Language=zh-CN\n").lang == LangMode::ZhCN);
        CHECK(ParseSettings(L"Language=bogus\n").lang == LangMode::ZhCN);
        Settings enS; enS.lang = LangMode::EnUS;
        CHECK(ParseSettings(SerializeSettings(enS)).lang == LangMode::EnUS);

        CHECK(HotkeyText(0, 0, true)            == L"Not Set");
        CHECK(HotkeyText(0, VK_XBUTTON1, true)  == L"Mouse4");
        CHECK(HotkeyText(0, VK_XBUTTON2, true)  == L"Mouse5");

        std::vector<std::wstring> cf = { L"crossfire" }, run = { L"crossfire" }, none;
        auto gDis = EvaluateRef(false, cf, run, L"crossfire", false, false, 0, 0, false, true);
        auto gNoT = EvaluateRef(true, none, run, L"crossfire", false, false, 0, 0, false, true);
        auto gNR  = EvaluateRef(true, cf, none, L"chrome", false, false, 0, 0, false, true);
        auto gLck = EvaluateRef(true, cf, run, L"crossfire", false, false, 0, 0, false, true);
        auto gUnl = EvaluateRef(true, cf, run, L"crossfire", true, true, 0, 0, false, true);
        CHECK(gDis.text == L"Disabled");
        CHECK(gNoT.text.find(L"No target") != std::wstring::npos && !gNoT.hint.empty());
        CHECK(gNR.text.find(L"crossfire") != std::wstring::npos && gNR.hint.find(L"auto-lock") != std::wstring::npos);
        CHECK(gLck.text.find(L"Locked") != std::wstring::npos);
        CHECK(gUnl.text.find(L"Unlocked") != std::wstring::npos && !gUnl.hint.empty());

        CHECK(NextFocusControl(ActiveTab::Settings, ControlId::ThemeSystem, false, false, false) == ControlId::LangZh);
        CHECK(NextFocusControl(ActiveTab::Settings, ControlId::LangZh,      false, false, false) == ControlId::LangEn);
        CHECK(NextFocusControl(ActiveTab::Settings, ControlId::LangEn,      false, false, false) == ControlId::BoundsVisible);

        const auto& zh = i18n::Get(false);
        const auto& en = i18n::Get(true);
        CHECK(zh.tabLock && en.tabLock && wcscmp(zh.tabLock, en.tabLock) != 0);
        CHECK(zh.langSegs[0] && en.langSegs[1]);
        CHECK(zh.rowQuickLockHk && en.rowQuickLockHk && wcscmp(zh.rowQuickLockHk, en.rowQuickLockHk) != 0);
        CHECK(zh.swLabels[5] && en.swLabels[5] && wcscmp(zh.swLabels[5], en.swLabels[5]) != 0);
        CHECK(zh.swLabels[6] && en.swLabels[6] && wcscmp(zh.swLabels[6], en.swLabels[6]) != 0);
        CHECK(zh.quickLockMonitorLabel && en.quickLockMonitorLabel);
        CHECK(zh.rowPollLock && en.rowPollLock && wcscmp(zh.rowPollLock, en.rowPollLock) != 0);
        CHECK(zh.quickLockEnter && en.quickLockEnter && wcscmp(zh.quickLockEnter, en.quickLockEnter) != 0);
        CHECK(zh.quickLockExit && en.quickLockExit && wcscmp(zh.quickLockExit, en.quickLockExit) != 0);
        CHECK(zh.matchedProcFmt && en.matchedProcFmt && wcscmp(zh.matchedProcFmt, en.matchedProcFmt) != 0);
        CHECK(zh.toastHkInvalid && en.toastHkInvalid && wcscmp(zh.toastHkInvalid, en.toastHkInvalid) != 0);
        CHECK(zh.toastHkConflict && en.toastHkConflict && wcscmp(zh.toastHkConflict, en.toastHkConflict) != 0);
        CHECK(zh.toastHkRegFailed && en.toastHkRegFailed && wcscmp(zh.toastHkRegFailed, en.toastHkRegFailed) != 0);
        CHECK(zh.toastSaveFailed && en.toastSaveFailed && wcscmp(zh.toastSaveFailed, en.toastSaveFailed) != 0);
        CHECK(zh.rowConfigDir && en.rowConfigDir && wcscmp(zh.rowConfigDir, en.rowConfigDir) != 0);
        CHECK(zh.cfgKindDefault && en.cfgKindDefault && wcscmp(zh.cfgKindDefault, en.cfgKindDefault) != 0);
        CHECK(zh.cfgKindPortable && en.cfgKindPortable && wcscmp(zh.cfgKindPortable, en.cfgKindPortable) != 0);
        CHECK(zh.cfgKindCustom && en.cfgKindCustom && wcscmp(zh.cfgKindCustom, en.cfgKindCustom) != 0);
        CHECK(zh.btnOpenDir && en.btnOpenDir && wcscmp(zh.btnOpenDir, en.btnOpenDir) != 0);
        CHECK(zh.btnChangeDir && en.btnChangeDir && wcscmp(zh.btnChangeDir, en.btnChangeDir) != 0);
        CHECK(zh.btnResetDir && en.btnResetDir && wcscmp(zh.btnResetDir, en.btnResetDir) != 0);
        CHECK(zh.dlgPickConfigDir && en.dlgPickConfigDir && wcscmp(zh.dlgPickConfigDir, en.dlgPickConfigDir) != 0);
        CHECK(zh.dlgConfigExistsTitle && en.dlgConfigExistsTitle && wcscmp(zh.dlgConfigExistsTitle, en.dlgConfigExistsTitle) != 0);
        CHECK(zh.dlgConfigExistsBody && en.dlgConfigExistsBody && wcscmp(zh.dlgConfigExistsBody, en.dlgConfigExistsBody) != 0);
        CHECK(zh.toastConfigMoved && en.toastConfigMoved && wcscmp(zh.toastConfigMoved, en.toastConfigMoved) != 0);
        CHECK(zh.toastConfigLoaded && en.toastConfigLoaded && wcscmp(zh.toastConfigLoaded, en.toastConfigLoaded) != 0);
        CHECK(zh.toastConfigReset && en.toastConfigReset && wcscmp(zh.toastConfigReset, en.toastConfigReset) != 0);
        CHECK(zh.toastConfigUnwritable && en.toastConfigUnwritable && wcscmp(zh.toastConfigUnwritable, en.toastConfigUnwritable) != 0);
        for (int ti = 0; ti < 7; ++ti) CHECK(zh.toastMsgs[ti] && en.toastMsgs[ti] && wcscmp(zh.toastMsgs[ti], en.toastMsgs[ti]) != 0);
    }

    /* Property 8: FgGraceTracker + IsLockableWindowRect + ClassifyFeedbackTransition 不变量（3,000 轮） */
    {
        FgGraceTracker g;
        unsigned long t = 0xFFFFF800ul;
        bool ok = true;
        for (int i = 0; i < 3000; ++i) {
            const bool raw = (nextRng() % 3u) != 0;
            t += 1ul + (nextRng() % 120ul);
            const FgGraceResult r = g.Update(raw, t, kFgLeaveGraceMs);
            if (raw && (!r.effectiveTarget || r.leftLong || g.InGrace())) { ok = false; break; }
            if (r.leftLong && (r.effectiveTarget || g.InGrace()))         { ok = false; break; }
            if (g.InGrace() && (!r.effectiveTarget || r.leftLong))        { ok = false; break; }
        }
        CHECK(ok);

        /* 同状态同 quickLock 下永不误触发提示；TempUnlock -> Idle 永不二次触发解锁提示 */
        bool fbOk = true;
        const UiState allStates[] = { UiState::Disabled, UiState::NoTarget, UiState::TargetNotRunning, UiState::Idle, UiState::Locked, UiState::TempUnlock };
        for (UiState st : allStates) {
            if (ClassifyFeedbackTransition(st, st, false, false, false) != FeedbackEvent::None) fbOk = false;
            if (ClassifyFeedbackTransition(st, st, true,  true,  false) != FeedbackEvent::None) fbOk = false;
            if (ClassifyFeedbackTransition(st, st, true,  true,  true)  != FeedbackEvent::None) fbOk = false;
        }
        if (ClassifyFeedbackTransition(UiState::TempUnlock, UiState::Idle, false, false, false) != FeedbackEvent::None) fbOk = false;
        CHECK(fbOk);

        /* 完整位于虚拟桌面内的合法矩形，当且仅当 w>=minW && h>=minH 才可锁 */
        const ClipRect vs = { -1280, -432, 2048, 1616 };
        bool rectOk = true;
        for (int i = 0; i < 1000; ++i) {
            long w = (long)(nextRng() % 1200u);
            long h = (long)(nextRng() % 900u);
            long x = -1000 + (long)(nextRng() % 1500u);
            long y = -200  + (long)(nextRng() % 700u);
            ClipRect r = { x, y, x + w, y + h };
            const bool expected = (w >= kMinAutoLockWidth && h >= kMinAutoLockHeight);
            if (IsLockableWindowRect(r, vs) != expected) { rectOk = false; break; }
        }
        CHECK(rectOk);
    }
}

static void TestCfStartupAndHoldEscAndQuickLockRegressions()
{
    printf("- CF startup tiny-box, Hold-Esc regressions, Quick-Lock & Feedback transitions\n");

    /* 1) Bug #3: CF 启动小框/启动页/离屏窗过滤 + 扩窗立即重贴 */
    const ClipRect vscreen = { -1280, -432, 2048, 1616 };
    CHECK(!IsLockableWindowRect({ 0, 0, 0, 0 }, vscreen));
    CHECK(!IsLockableWindowRect({ 100, 100, 50, 200 }, vscreen));           /* 倒置 */
    CHECK(!IsLockableWindowRect({ 0, 0, 1, 1 }, vscreen));                  /* 1x1 占位窗 */
    CHECK(!IsLockableWindowRect({ 0, 0, 160, 39 }, vscreen));               /* Win32 最小化/初始化小框 */
    CHECK(!IsLockableWindowRect({ 100, 100, 300, 300 }, vscreen));          /* 200x200 启动窗 */
    CHECK(!IsLockableWindowRect({ 0, 0, 320, 240 }, vscreen));              /* 320x240 启动窗 */
    CHECK(!IsLockableWindowRect({ 0, 0, 400, 300 }, vscreen));              /* 400x300 启动页 */
    CHECK(!IsLockableWindowRect({ 0, 0, 479, 360 }, vscreen));              /* 宽差 1px */
    CHECK(!IsLockableWindowRect({ 0, 0, 480, 359 }, vscreen));              /* 高差 1px */
    CHECK(!IsLockableWindowRect({ 0, 0, 600, 240 }, vscreen));              /* 扁平启动横幅 */
    CHECK(!IsLockableWindowRect({ -32000, -32000, -31000, -31000 }, vscreen)); /* 离屏幽灵窗 */
    CHECK(!IsLockableWindowRect({ 1900, 0, 2600, 800 }, vscreen));          /* 大部分移出屏幕：可见宽仅 148 < 480 */

    CHECK(IsLockableWindowRect({ 0, 0, 480, 360 }, vscreen));               /* 恰好下限 */
    CHECK(IsLockableWindowRect({ 0, 0, 640, 480 }, vscreen));               /* 经典最小游戏分辨率 */
    CHECK(IsLockableWindowRect({ 0, 0, 1024, 768 }, vscreen));              /* CF 大厅 */
    CHECK(IsLockableWindowRect({ 0, 0, 1920, 1080 }, vscreen));             /* 全屏游戏 */
    CHECK(IsLockableWindowRect({ -10, 0, 630, 480 }, vscreen));             /* 边缘略出界，可见区仍 >= 480x360 */
    CHECK(IsLockableWindowRect({ 0, 0, 200, 150 }, vscreen, kMinQuickLockWidth, kMinQuickLockHeight));
    CHECK(!IsLockableWindowRect({ 0, 0, 120, 100 }, vscreen, kMinQuickLockWidth, kMinQuickLockHeight));
    CHECK(IsLockableWindowRect({ 0, 0, 500, 400 }, { 0, 0, 0, 0 }));        /* 无虚拟桌面兜底 */

    /* 扩窗/切窗时绕过 PollLockedMs 节流立即重贴 */
    CHECK(!ShouldReapplyClipTick(true, false, 1010u, 1000u, 60u));          /* 未变且未到 60ms -> 跳过 */
    CHECK( ShouldReapplyClipTick(true, true,  1010u, 1000u, 60u));          /* 窗口扩容 -> 零延迟立即重贴 */
    CHECK( ShouldReapplyClipTick(false, false, 1000u, 1000u, 60u));         /* 首次锁定 -> 立即贴 */

    /* IsClipRectRestricted: 用于 TempUnlock 期间对抗游戏重贴 ClipCursor */
    CHECK(!IsClipRectRestricted(vscreen, vscreen));
    CHECK( IsClipRectRestricted({ 0, 0, 1920, 1080 }, vscreen));
    CHECK( IsClipRectRestricted({ -1279, -432, 2048, 1616 }, vscreen));
    CHECK(!IsClipRectRestricted({ 0, 0, 0, 0 }, vscreen));

    /* CF 启动小框期 windowLockable=false：状态保持 Idle，绝不误报 Locked / 误弹提示 */
    {
        std::vector<std::wstring> cf = { L"crossfire" };
        GuidanceOutput gSmall = EvaluateRef(true, cf, cf, L"crossfire", false, false, 0, VK_ESCAPE, true, false, false, L"", false);
        CHECK(gSmall.state == UiState::Idle);
        GuidanceOutput gReady = EvaluateRef(true, cf, cf, L"crossfire", false, false, 0, VK_ESCAPE, true, false, false, L"", true);
        CHECK(gReady.state == UiState::Locked);
    }

    /* 2) Bug #4: HoldMs=10 + Esc 的 latched_ 翻转陷阱与按住覆盖兜底 */
    {
        UnlockSwitch u;
        u.SetHoldMs(10);
        const DWORD T = 200000;

        /* 玩家在游戏里点按 Esc 50ms (>=10ms) -> 自动进入 latched_ 保持解锁 */
        CHECK(u.Update(true,  false, true, true, T));
        CHECK(u.ActivelyHeld());
        CHECK(u.Update(false, false, true, true, T + 50));
        CHECK(u.Latched() && u.Unlocked() && !u.ActivelyHeld());

        /* 场景 A: latched 态短按 Esc 60ms (<200ms) -> 正常点按锁回 */
        CHECK(!u.Update(true,  false, true, true, T + 200));
        CHECK(!u.Latched());
        CHECK(!u.Update(false, false, true, true, T + 260));
        CHECK(!u.Unlocked() && !u.Latched());

        /* 场景 B: 再次进入 latched 态，用户以为锁着并“持续按住 Esc”想要解锁 -> >=200ms 自动反悔解锁且松手保持 */
        CHECK(u.Update(true,  false, true, true, T + 400));
        CHECK(u.Update(false, false, true, true, T + 440)); /* latched_ = true */
        CHECK(u.Latched());
        CHECK(!u.Update(true, false, true, true, T + 600));                  /* 按下瞬间先按点按锁回处理 */
        CHECK(!u.Update(true, false, true, true, T + 600 + kRelockHoldOverrideMs - 1));
        CHECK( u.Update(true, false, true, true, T + 600 + kRelockHoldOverrideMs));     /* 持续按住 >=200ms：强制切回解锁！ */
        CHECK(u.ActivelyHeld() && !u.Latched());
        CHECK( u.Update(false, false, true, true, T + 600 + kRelockHoldOverrideMs + 50)); /* 松手自然保持解锁 */
        CHECK(u.Latched() && u.Unlocked());

        /* 场景 C: HoldMs=400 较大时，按住反悔阈值遵循 max(400, 200) = 400ms */
        UnlockSwitch u400;
        u400.SetHoldMs(400);
        CHECK(u400.Update(true,  false, true, true, T));
        CHECK(u400.Update(false, false, true, true, T + 400));
        CHECK(u400.Latched());
        CHECK(!u400.Update(true, false, true, true, T + 600));
        CHECK(!u400.Update(true, false, true, true, T + 999));
        CHECK( u400.Update(true, false, true, true, T + 1000));
        CHECK(u400.ActivelyHeld());
        CHECK( u400.Update(false, false, true, true, T + 1050));
        CHECK(u400.Latched());

        /* 场景 D: DWORD 32-bit 回绕下按住反悔仍精确成立 */
        UnlockSwitch uWrap;
        uWrap.SetHoldMs(10);
        const DWORD nearMax = 0xFFFFFF80u;
        CHECK(uWrap.Update(true,  false, true, true, nearMax));
        CHECK(uWrap.Update(false, false, true, true, nearMax + 20));
        CHECK(uWrap.Latched());
        CHECK(!uWrap.Update(true, false, true, true, nearMax + 40));
        CHECK( uWrap.Update(true, false, true, true, nearMax + 40 + kRelockHoldOverrideMs));
        CHECK(uWrap.Unlocked());
    }

    /* 3) Bug #4: FgGraceTracker + UnlockSwitch 联动抵御 <150ms 前台瞬态闪烁 + 保护副屏不自动锁回 */
    {
        FgGraceTracker grace;
        UnlockSwitch u;
        u.SetHoldMs(10);
        const unsigned long T = 500000ul;

        /* 冷启动非目标前台：不进宽限，允许 0Hz 休眠 */
        auto r0 = grace.Update(false, T);
        CHECK(!r0.effectiveTarget && r0.leftLong && !grace.InGrace());

        /* 切入 CF 并按住 Esc 保持解锁 */
        auto r1 = grace.Update(true, T + 10);
        CHECK(r1.effectiveTarget && !r1.leftLong);
        CHECK(u.Update(true,  false, r1.effectiveTarget, true, T + 10));
        CHECK(u.Update(false, false, r1.effectiveTarget, true, T + 30));
        CHECK(u.Latched());

        /* 40ms 前台闪烁（如 GetForegroundWindow 短暂返回 NULL / IME）：latched_ 绝不能被误清空 */
        auto r2 = grace.Update(false, T + 50);
        CHECK(r2.effectiveTarget && !r2.leftLong && grace.InGrace());
        CHECK(u.Update(false, false, r2.effectiveTarget, false, T + 50));
        CHECK(u.Latched());
        auto r3 = grace.Update(false, T + 90);
        CHECK(r3.effectiveTarget && !r3.leftLong && grace.InGrace());
        CHECK(u.Update(false, false, r3.effectiveTarget, false, T + 90));
        CHECK(u.Latched());

        /* 闪烁恢复：依然保持解锁；鼠标从副屏移回游戏窗内不点左键 -> 依然保持解锁（副屏回归不自动锁回！） */
        auto r4 = grace.Update(true, T + 100);
        CHECK(r4.effectiveTarget && !r4.leftLong && !grace.InGrace());
        CHECK(u.Update(false, false, r4.effectiveTarget, true, T + 100));
        CHECK(u.Latched());

        /* 真正切走前台持续 >=150ms：宽限到期 -> 复位解锁态 + 允许释放 ClipCursor + 回到 0Hz */
        auto r5 = grace.Update(false, T + 200);
        CHECK(r5.effectiveTarget && !r5.leftLong);
        auto r6 = grace.Update(false, T + 200 + kFgLeaveGraceMs - 1);
        CHECK(r6.effectiveTarget && !r6.leftLong);
        auto r7 = grace.Update(false, T + 200 + kFgLeaveGraceMs);
        CHECK(!r7.effectiveTarget && r7.leftLong && !grace.InGrace());
        CHECK(!u.Update(false, false, r7.effectiveTarget, false, T + 200 + kFgLeaveGraceMs));
        CHECK(!u.Unlocked() && !u.Latched());

        /* DWORD 回绕安全 */
        grace.Reset();
        CHECK(grace.Update(true, 0xFFFFFFC0ul).effectiveTarget);
        CHECK(grace.Update(false, 0xFFFFFFE0ul).effectiveTarget);
        CHECK(!grace.Update(false, 0xFFFFFFE0ul + kFgLeaveGraceMs).effectiveTarget);
    }

    /* 4) Requirement #1 & #2: Quick-Lock 推导与 FeedbackEvent 状态迁移分类 */
    {
        std::vector<std::wstring> none, run = { L"notepad" };
        /* 无目标、甚至总开关关闭时，快速锁定仍能锁定未在列表中的窗口且不修改目标列表 */
        auto qZh = EvaluateRef(false, none, run, L"notepad", false, false, 0, 0, false, false, true, L"notepad", true);
        CHECK(qZh.state == UiState::Locked && qZh.text.find(L"快速锁定") != std::wstring::npos && qZh.text.find(L"notepad") != std::wstring::npos);
        auto qEn = EvaluateRef(false, none, run, L"notepad", false, false, 0, 0, false, true, true, L"Current Monitor", true);
        CHECK(qEn.state == UiState::Locked && qEn.text.find(L"Quick-Lock") != std::wstring::npos && qEn.text.find(L"Current Monitor") != std::wstring::npos);
        /* 快速锁定下按住临时解锁热键 -> TempUnlock */
        auto qUnl = EvaluateRef(true, none, run, L"notepad", true, true, 0, 0, false, false, true, L"notepad", true);
        CHECK(qUnl.state == UiState::TempUnlock && !qUnl.hint.empty());
        /* 快速锁定窗暂不可锁 -> Idle */
        auto qBad = EvaluateRef(true, none, run, L"notepad", false, false, 0, 0, false, false, true, L"notepad", false);
        CHECK(qBad.state == UiState::Idle);

        /* FeedbackEvent 分类矩阵 */
        CHECK(ClassifyFeedbackTransition(UiState::Idle, UiState::Locked, false, false, false)             == FeedbackEvent::Locked);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::TempUnlock, false, false, false)       == FeedbackEvent::Unlocked);
        CHECK(ClassifyFeedbackTransition(UiState::TempUnlock, UiState::Idle, false, false, false)         == FeedbackEvent::None);
        CHECK(ClassifyFeedbackTransition(UiState::TempUnlock, UiState::Locked, false, false, false)       == FeedbackEvent::Locked);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::Idle, false, false, false)             == FeedbackEvent::Unlocked);
        CHECK(ClassifyFeedbackTransition(UiState::Idle, UiState::TargetNotRunning, false, false, false)   == FeedbackEvent::None);
        CHECK(ClassifyFeedbackTransition(UiState::TargetNotRunning, UiState::Idle, false, false, false)   == FeedbackEvent::None);
        CHECK(ClassifyFeedbackTransition(UiState::NoTarget, UiState::Idle, false, false, false)           == FeedbackEvent::None);
        CHECK(ClassifyFeedbackTransition(UiState::Idle, UiState::Disabled, false, false, false)           == FeedbackEvent::Disabled);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::Disabled, false, false, false)         == FeedbackEvent::Disabled);
        CHECK(ClassifyFeedbackTransition(UiState::Disabled, UiState::Idle, false, false, false)           == FeedbackEvent::Enabled);
        CHECK(ClassifyFeedbackTransition(UiState::Disabled, UiState::Locked, false, false, false)         == FeedbackEvent::Locked);
        CHECK(ClassifyFeedbackTransition(UiState::Idle, UiState::Locked, false, true, false)              == FeedbackEvent::QuickLocked);
        CHECK(ClassifyFeedbackTransition(UiState::Idle, UiState::Locked, false, true, true)               == FeedbackEvent::QuickLockedMonitor);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::TempUnlock, true, true, false)         == FeedbackEvent::Unlocked);
        CHECK(ClassifyFeedbackTransition(UiState::TempUnlock, UiState::Locked, true, true, false)         == FeedbackEvent::QuickLocked);
        CHECK(ClassifyFeedbackTransition(UiState::TempUnlock, UiState::Locked, true, true, true)          == FeedbackEvent::QuickLockedMonitor);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::Idle, true, false, false)              == FeedbackEvent::QuickUnlocked);
        CHECK(ClassifyFeedbackTransition(UiState::TempUnlock, UiState::Idle, true, false, false)          == FeedbackEvent::QuickUnlocked);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::Disabled, true, false, false)          == FeedbackEvent::Disabled);
        CHECK(ClassifyFeedbackTransition(UiState::Locked, UiState::Locked, true, false, false)            == FeedbackEvent::None);
    }
}

static void TestConfigIoAndHotkeyConflicts()
{
    printf("- Config IO (RememberSelection, AutoStartSync, DecodeConfigBytes, Migration) & 3-way Hotkey Conflicts\n");

    /* 1) #8 三路热键冲突检测（临时解锁 / 全局启停 / 快速锁定） */
    {
        CHECK(!HotkeysConflict(0, 0, 0, 0));
        CHECK(!HotkeysConflict(0, 0, MOD_CONTROL, 'L'));
        CHECK(!HotkeysConflict(MOD_CONTROL | MOD_ALT, 0, MOD_CONTROL | MOD_ALT, 'L')); /* 纯修饰解锁 vs 全局键：不误报 */
        CHECK( HotkeysConflict(0, VK_F8, 0, VK_F8));
        CHECK( HotkeysConflict(MOD_CONTROL | MOD_SHIFT, 'Q', MOD_CONTROL | MOD_SHIFT, 'Q'));
        CHECK(!HotkeysConflict(MOD_CONTROL, 'Q', MOD_CONTROL | MOD_SHIFT, 'Q'));
        CHECK(!HotkeysConflict(MOD_CONTROL, 'Q', MOD_CONTROL, 'L'));

        const HotkeyBinding unlMod = { MOD_CONTROL | MOD_ALT, 0 };
        const HotkeyBinding unlKey = { 0, VK_F8 };
        const HotkeyBinding tgl    = { MOD_CONTROL | MOD_ALT, 'L' };
        const HotkeyBinding qlk    = { MOD_CONTROL | MOD_SHIFT, 'Q' };

        /* 纯修饰解锁与带主键全局热键不冲突 */
        CHECK(FindHotkeyConflict(HotkeySlot::Toggle,    MOD_CONTROL | MOD_ALT, 'L', unlMod, { 0, 0 }, qlk) == HotkeySlot::None);
        CHECK(FindHotkeyConflict(HotkeySlot::QuickLock, MOD_CONTROL | MOD_ALT, 'Q', unlMod, tgl, { 0, 0 }) == HotkeySlot::None);
        CHECK(FindHotkeyConflict(HotkeySlot::Unlock,    MOD_CONTROL | MOD_ALT, 0,   unlMod, tgl, qlk)      == HotkeySlot::None);

        /* 任意两槽相同 (mods, vk) 必检出冲突 */
        CHECK(FindHotkeyConflict(HotkeySlot::Toggle,    0, VK_F8,                   unlKey, { 0, 0 }, qlk) == HotkeySlot::Unlock);
        CHECK(FindHotkeyConflict(HotkeySlot::QuickLock, 0, VK_F8,                   unlKey, tgl, { 0, 0 }) == HotkeySlot::Unlock);
        CHECK(FindHotkeyConflict(HotkeySlot::Unlock,    MOD_CONTROL | MOD_ALT, 'L', unlKey, tgl, qlk)      == HotkeySlot::Toggle);
        CHECK(FindHotkeyConflict(HotkeySlot::Unlock,    MOD_CONTROL | MOD_SHIFT,'Q',unlKey, tgl, qlk)      == HotkeySlot::QuickLock);
        CHECK(FindHotkeyConflict(HotkeySlot::Toggle,    MOD_CONTROL | MOD_SHIFT,'Q',unlMod, tgl, qlk)      == HotkeySlot::QuickLock);
        CHECK(FindHotkeyConflict(HotkeySlot::QuickLock, MOD_CONTROL | MOD_ALT, 'L', unlMod, tgl, qlk)      == HotkeySlot::Toggle);

        /* 同一槽重录相同按键不应报自冲突 */
        CHECK(FindHotkeyConflict(HotkeySlot::Unlock,    0, VK_F8,                   unlKey, tgl, qlk)      == HotkeySlot::None);
        CHECK(FindHotkeyConflict(HotkeySlot::Toggle,    MOD_CONTROL | MOD_ALT, 'L', unlKey, tgl, qlk)      == HotkeySlot::None);
        CHECK(FindHotkeyConflict(HotkeySlot::QuickLock, MOD_CONTROL | MOD_SHIFT,'Q',unlKey, tgl, qlk)      == HotkeySlot::None);

        /* 全局槽 vk==0 即使残留 mods 也视为未设置，不与纯修饰解锁误冲突 */
        CHECK(FindHotkeyConflict(HotkeySlot::Unlock, MOD_CONTROL, 0, { 0, 0 }, { MOD_CONTROL, 0 }, { MOD_CONTROL, 0 }) == HotkeySlot::None);
    }

    /* 2) #3 跨副本自启同步决策 PlanAutoStartSync 全分支 */
    {
        /* 正式目录 exe 仍存在 -> 临时副本不得覆写注册表，也不得往副本 INI 写 AutoStart=1 */
        AutoStartSyncPlan p1 = PlanAutoStartSync(true, L"C:\\Formal\\CursorLock.exe", true, L"C:\\Temp\\CursorLock.exe", false);
        CHECK(!p1.effectiveAutoStart && !p1.saveConfig && !p1.repairRegistryPath);
        AutoStartSyncPlan p2 = PlanAutoStartSync(true, L"C:\\Formal\\CursorLock.exe", true, L"C:\\Temp\\CursorLock.exe", true);
        CHECK(!p2.effectiveAutoStart && !p2.saveConfig && !p2.repairRegistryPath);

        /* 原目录已挪走（regTargetExists==false）-> 自动修复注册表路径并同步 cfg.autoStart=true */
        AutoStartSyncPlan p3 = PlanAutoStartSync(true, L"C:\\OldDir\\CursorLock.exe", false, L"C:\\NewDir\\CursorLock.exe", false);
        CHECK(p3.effectiveAutoStart && p3.saveConfig && p3.repairRegistryPath);
        AutoStartSyncPlan p4 = PlanAutoStartSync(true, L"C:\\OldDir\\CursorLock.exe", false, L"C:\\NewDir\\CursorLock.exe", true);
        CHECK(p4.effectiveAutoStart && !p4.saveConfig && p4.repairRegistryPath);

        /* 路径一致（忽略大小写、引号与斜杠）-> 不重复写注册表，仅在 INI 不一致时保存 */
        AutoStartSyncPlan p5 = PlanAutoStartSync(true, L"\"c:/formal/cursorlock.exe\"", true, L"C:\\Formal\\CursorLock.exe", false);
        CHECK(p5.effectiveAutoStart && p5.saveConfig && !p5.repairRegistryPath);
        AutoStartSyncPlan p6 = PlanAutoStartSync(true, L"C:\\Formal\\CursorLock.exe", true, L"C:\\Formal\\CursorLock.exe", true);
        CHECK(p6.effectiveAutoStart && !p6.saveConfig && !p6.repairRegistryPath);

        /* 注册表未启用（含任务管理器 StartupApproved 禁用）-> 同步关闭 */
        AutoStartSyncPlan p7 = PlanAutoStartSync(false, L"", false, L"C:\\Formal\\CursorLock.exe", true);
        CHECK(!p7.effectiveAutoStart && p7.saveConfig && !p7.repairRegistryPath);
        AutoStartSyncPlan p8 = PlanAutoStartSync(false, L"", false, L"C:\\Formal\\CursorLock.exe", false);
        CHECK(!p8.effectiveAutoStart && !p8.saveConfig && !p8.repairRegistryPath);
    }

    /* 3) #10 DecodeConfigBytes 多编码解码（UTF-8 / UTF-8 BOM / UTF-16LE / UTF-16BE / CP_ACP 回退） */
    {
        CHECK(DecodeConfigBytes("").empty());
        CHECK(DecodeConfigBytes("\xEF\xBB\xBF").empty());

        const std::string utf8Raw = "; \xE9\x85\x8D\xE7\xBD\xAE\r\nEnabled=0\r\nKeywords=cfhd\r\n";
        const std::wstring decUtf8 = DecodeConfigBytes(utf8Raw);
        CHECK(decUtf8.find(L"\x914D\x7F6E") != std::wstring::npos);
        CHECK(ParseSettings(decUtf8).enabled == false);

        const std::wstring decUtf8Bom = DecodeConfigBytes(std::string("\xEF\xBB\xBF") + utf8Raw);
        CHECK(decUtf8Bom == decUtf8);

        /* UTF-16LE BOM (FF FE) */
        const std::wstring sample = L"Enabled=0\r\nKeywords=crossfire\r\nHoldMs=321\r\n";
        std::string u16le("\xFF\xFE", 2);
        for (wchar_t ch : sample) {
            u16le.push_back((char)(ch & 0xFF));
            u16le.push_back((char)((ch >> 8) & 0xFF));
        }
        const Settings sLe = ParseSettings(DecodeConfigBytes(u16le));
        CHECK(sLe.enabled == false && sLe.keywords.size() == 1 && sLe.keywords[0] == L"crossfire" && sLe.holdMs == 321);

        /* UTF-16BE BOM (FE FF) */
        std::string u16be("\xFE\xFF", 2);
        for (wchar_t ch : sample) {
            u16be.push_back((char)((ch >> 8) & 0xFF));
            u16be.push_back((char)(ch & 0xFF));
        }
        const Settings sBe = ParseSettings(DecodeConfigBytes(u16be));
        CHECK(sBe.enabled == false && sBe.keywords.size() == 1 && sBe.keywords[0] == L"crossfire" && sBe.holdMs == 321);

        /* 奇数长度 UTF-16LE/BE（含尾部孤字节）：安全忽略尾字节，不越界不崩 */
        CHECK(DecodeConfigBytes(std::string("\xFF\xFE\x41", 3)).empty());
        CHECK(DecodeConfigBytes(std::string("\xFF\xFE\x41\x00\x42", 5)) == L"A");
        CHECK(DecodeConfigBytes(std::string("\xFE\xFF\x41", 3)).empty());
        CHECK(DecodeConfigBytes(std::string("\xFE\xFF\x00\x41\x42", 5)) == L"A");

        /* 非法 UTF-8 / GBK(ANSI) 回退 CP_ACP：不丢配置，且在 CP936 下正确还原中文 */
        const std::string ansiRaw = "; \xC5\xE4\xD6\xC3\r\nEnabled=0\r\nKeywords=cfhd\r\nHoldMs=654\r\n";
        const std::wstring decAnsi = DecodeConfigBytes(ansiRaw);
        const Settings sAnsi = ParseSettings(decAnsi);
        CHECK(!decAnsi.empty());
        CHECK(sAnsi.enabled == false && sAnsi.keywords.size() == 1 && sAnsi.keywords[0] == L"cfhd" && sAnsi.holdMs == 654);
        if (GetACP() == 936u) CHECK(decAnsi.find(L"\x914D\x7F6E") != std::wstring::npos);
    }

    /* 4) #2 RememberSelection=0/1 文件持久化 + #11 %APPDATA% 迁移 + UTF-16LE 文件加载（临时目录隔离并清理） */
    {
        wchar_t tmpRoot[MAX_PATH] = {};
        const DWORD n = GetTempPathW(MAX_PATH, tmpRoot);
        CHECK(n > 0 && n < MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            wchar_t sub[96] = {};
            swprintf_s(sub, 96, L"CursorLockTest_%lu_%lu", (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
            const std::wstring dir = std::wstring(tmpRoot) + sub;
            CHECK(CreateDirectoryW(dir.c_str(), nullptr) != FALSE);

            const std::wstring iniRememberOn  = dir + L"\\rem1.ini";
            const std::wstring iniRememberOff = dir + L"\\rem0.ini";
            const std::wstring iniRawOff      = dir + L"\\raw0.ini";
            const std::wstring iniSrcPort     = dir + L"\\portable.ini";
            const std::wstring iniDstApp      = dir + L"\\appdata.ini";
            const std::wstring iniMissing     = dir + L"\\missing.ini";
            const std::wstring iniDst2        = dir + L"\\appdata2.ini";
            const std::wstring iniUtf16       = dir + L"\\utf16.ini";

            auto writeRaw = [](const std::wstring& path, const std::string& bytes) -> bool {
                HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (f == INVALID_HANDLE_VALUE) return false;
                DWORD w = 0;
                const BOOL ok = bytes.empty() || (WriteFile(f, bytes.data(), (DWORD)bytes.size(), &w, nullptr) && w == (DWORD)bytes.size());
                CloseHandle(f);
                return ok != FALSE;
            };

            /* #2 RememberSelection=1 保留目标；RememberSelection=0 写盘与加载均清空目标 */
            Settings s1; s1.rememberSelection = true; s1.keywords = { L"cfhd", L"valorant" };
            CHECK(SaveSettingsToFile(iniRememberOn, s1));
            Settings r1 = LoadSettingsFromFile(iniRememberOn);
            CHECK(r1.rememberSelection == true && r1.keywords.size() == 2 && r1.keywords[0] == L"cfhd" && r1.keywords[1] == L"valorant");

            Settings s0; s0.rememberSelection = false; s0.keywords = { L"cfhd" };
            CHECK(SaveSettingsToFile(iniRememberOff, s0));
            Settings r0 = LoadSettingsFromFile(iniRememberOff);
            CHECK(r0.rememberSelection == false && r0.keywords.empty());

            CHECK(writeRaw(iniRawOff, "RememberSelection=0\r\nKeywords=crossfire\r\n"));
            Settings rRaw = LoadSettingsFromFile(iniRawOff);
            CHECK(rRaw.rememberSelection == false && rRaw.keywords.empty());

            /* #11 只读目录回退 %APPDATA% 迁移：目标不存在时迁入，目标已存在时绝不覆盖 */
            CHECK(writeRaw(iniSrcPort, "Enabled=0\r\nKeywords=mygame\r\nHoldMs=777\r\n"));
            CHECK(MigrateConfigIfNeeded(iniSrcPort, iniDstApp) == true);
            Settings rMig = LoadSettingsFromFile(iniDstApp);
            CHECK(rMig.enabled == false && rMig.keywords.size() == 1 && rMig.keywords[0] == L"mygame" && rMig.holdMs == 777);

            CHECK(writeRaw(iniSrcPort, "Enabled=1\r\nHoldMs=123\r\n"));
            CHECK(MigrateConfigIfNeeded(iniSrcPort, iniDstApp) == false);
            CHECK(LoadSettingsFromFile(iniDstApp).holdMs == 777);
            CHECK(MigrateConfigIfNeeded(iniMissing, iniDst2) == false);
            CHECK(MigrateConfigIfNeeded(iniSrcPort, iniSrcPort) == false);

            /* #10 UTF-16LE INI 端到端加载 */
            const std::wstring u16Txt = L"Enabled=0\r\nKeywords=utf16game\r\nHoldMs=555\r\n";
            std::string u16Bytes("\xFF\xFE", 2);
            for (wchar_t ch : u16Txt) { u16Bytes.push_back((char)(ch & 0xFF)); u16Bytes.push_back((char)((ch >> 8) & 0xFF)); }
            CHECK(writeRaw(iniUtf16, u16Bytes));
            Settings rU16 = LoadSettingsFromFile(iniUtf16);
            CHECK(rU16.enabled == false && rU16.keywords.size() == 1 && rU16.keywords[0] == L"utf16game" && rU16.holdMs == 555);

            DeleteFileW(iniRememberOn.c_str());
            DeleteFileW(iniRememberOff.c_str());
            DeleteFileW(iniRawOff.c_str());
            DeleteFileW(iniSrcPort.c_str());
            DeleteFileW(iniDstApp.c_str());
            DeleteFileW(iniDst2.c_str());
            DeleteFileW(iniUtf16.c_str());
            RemoveDirectoryW(dir.c_str());
        }
    }

    /* 5) Scheme A: 默认 %APPDATA% + 便携兼容 + 自定义配置目录与安全切换 */
    {
        CHECK(NormalizeConfigDir(L"  \"C:/Users/Test//CursorLock/\"  ") == L"C:\\Users\\Test\\CursorLock");
        CHECK(NormalizeConfigDir(L"C:") == L"C:\\");
        CHECK(NormalizeConfigDir(L"C:\\") == L"C:\\");
        CHECK(PathsEqualIgnoreCase(L"c:/foo/bar/", L"\"C:\\FOO\\BAR\""));

        wchar_t tmpRoot[MAX_PATH] = {};
        const DWORD n = GetTempPathW(MAX_PATH, tmpRoot);
        CHECK(n > 0 && n < MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            wchar_t sub[96] = {};
            swprintf_s(sub, 96, L"CursorLockCfgLoc_%lu_%lu", (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
            const std::wstring root     = std::wstring(tmpRoot) + sub;
            const std::wstring exeClean = root + L"\\exe_clean";
            const std::wstring exePort  = root + L"\\exe_port";
            const std::wstring appDir   = root + L"\\appdata\\CursorLock";
            const std::wstring customA  = root + L"\\custom_a";
            const std::wstring customB  = root + L"\\custom_b";
            const std::wstring customEx = root + L"\\custom_existing";
            const std::wstring blocker  = root + L"\\not_a_dir.txt";

            CHECK(CreateDirectoryW(root.c_str(), nullptr) != FALSE);
            CHECK(CreateDirectoryW(exeClean.c_str(), nullptr) != FALSE);
            CHECK(CreateDirectoryW(exePort.c_str(), nullptr) != FALSE);
            CHECK(CreateDirectoryW(customA.c_str(), nullptr) != FALSE);
            CHECK(CreateDirectoryW(customB.c_str(), nullptr) != FALSE);
            CHECK(CreateDirectoryW(customEx.c_str(), nullptr) != FALSE);

            auto writeRaw = [](const std::wstring& path, const std::string& bytes) -> bool {
                HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (f == INVALID_HANDLE_VALUE) return false;
                DWORD w = 0;
                const BOOL ok = bytes.empty() || (WriteFile(f, bytes.data(), (DWORD)bytes.size(), &w, nullptr) && w == (DWORD)bytes.size());
                CloseHandle(f);
                return ok != FALSE;
            };
            auto dirHasAnyFile = [](const std::wstring& d) -> bool {
                WIN32_FIND_DATAW fd = {};
                HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
                if (h == INVALID_HANDLE_VALUE) return false;
                bool any = false;
                do {
                    if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) { any = true; break; }
                } while (FindNextFileW(h, &fd));
                FindClose(h);
                return any;
            };

            /* (1) 新用户（无便携 INI、无指针）-> 默认 %APPDATA%\CursorLock，且 exeDir 零文件残留 */
            const ConfigLocation locDef = ResolveConfigLocation(exeClean, appDir);
            CHECK(locDef.kind == ConfigPathKind::DefaultAppData);
            CHECK(PathsEqualIgnoreCase(locDef.dirPath, appDir));
            CHECK(PathsEqualIgnoreCase(locDef.iniPath, appDir + L"\\CursorLock.ini"));
            CHECK(!dirHasAnyFile(exeClean));

            /* (2) 便携模式（exeDir\CursorLock.ini 已存在且可写）-> Portable */
            CHECK(writeRaw(exePort + L"\\CursorLock.ini", "HoldMs=222\r\nKeywords=portgame\r\n"));
            CHECK(ConfigFileExistsInDir(exePort));
            const ConfigLocation locPort = ResolveConfigLocation(exePort, appDir);
            CHECK(locPort.kind == ConfigPathKind::Portable);
            CHECK(PathsEqualIgnoreCase(locPort.dirPath, exePort));
            CHECK(PathsEqualIgnoreCase(locPort.iniPath, exePort + L"\\CursorLock.ini"));

            /* (3) 自定义指针 config_path.txt -> Custom；指向已删或不可写目录 -> 平滑回落 DefaultAppData 且不重建已删目录 */
            CHECK(SaveConfigPointer(appDir, customA));
            const ConfigLocation locCust = ResolveConfigLocation(exeClean, appDir);
            CHECK(locCust.kind == ConfigPathKind::Custom);
            CHECK(PathsEqualIgnoreCase(locCust.dirPath, customA));
            CHECK(PathsEqualIgnoreCase(locCust.iniPath, customA + L"\\CursorLock.ini"));
            /* 便携模式优先级仍高于指针 */
            CHECK(ResolveConfigLocation(exePort, appDir).kind == ConfigPathKind::Portable);

            CHECK(RemoveDirectoryW(customA.c_str()) != FALSE);
            const ConfigLocation locFallDel = ResolveConfigLocation(exeClean, appDir);
            CHECK(locFallDel.kind == ConfigPathKind::DefaultAppData);
            CHECK(GetFileAttributesW(customA.c_str()) == INVALID_FILE_ATTRIBUTES);

            CHECK(writeRaw(blocker, "file-not-dir"));
            CHECK(SaveConfigPointer(appDir, blocker));
            CHECK(ResolveConfigLocation(exeClean, appDir).kind == ConfigPathKind::DefaultAppData);
            CHECK(SaveConfigPointer(appDir, appDir));
            CHECK(ResolveConfigLocation(exeClean, appDir).kind == ConfigPathKind::DefaultAppData);
            CHECK(SaveConfigPointer(appDir, L""));

            /* (4) SwitchConfigDirectory：Default -> Custom -> Default */
            Settings cur, out;
            cur.holdMs = 333; cur.keywords = { L"gameA" };
            const SwitchConfigDirResult sw1 = SwitchConfigDirectory(exeClean, appDir, appDir + L"\\CursorLock.ini", customB, false, cur, out);
            CHECK(sw1.ok && !sw1.loadedExisting && sw1.loc.kind == ConfigPathKind::Custom);
            CHECK(PathsEqualIgnoreCase(sw1.loc.dirPath, customB));
            CHECK(ResolveConfigLocation(exeClean, appDir).kind == ConfigPathKind::Custom);
            CHECK(LoadSettingsFromFile(sw1.loc.iniPath).holdMs == 333);

            cur.holdMs = 444;
            const SwitchConfigDirResult sw2 = SwitchConfigDirectory(exeClean, appDir, sw1.loc.iniPath, L"", false, cur, out);
            CHECK(sw2.ok && !sw2.loadedExisting && sw2.loc.kind == ConfigPathKind::DefaultAppData);
            CHECK(GetFileAttributesW(GetConfigPointerPath(appDir).c_str()) == INVALID_FILE_ATTRIBUTES);
            CHECK(ResolveConfigLocation(exeClean, appDir).kind == ConfigPathKind::DefaultAppData);
            CHECK(LoadSettingsFromFile(sw2.loc.iniPath).holdMs == 444);

            /* (5) SwitchConfigDirectory：Portable -> Custom（删除旧便携 INI 避免下次启动被 Priority 1 遮蔽） */
            cur.holdMs = 555;
            const SwitchConfigDirResult sw3 = SwitchConfigDirectory(exePort, appDir, exePort + L"\\CursorLock.ini", customB, false, cur, out);
            CHECK(sw3.ok && !sw3.loadedExisting && sw3.loc.kind == ConfigPathKind::Custom);
            CHECK(!ConfigFileExistsInDir(exePort));
            const ConfigLocation afterPortMove = ResolveConfigLocation(exePort, appDir);
            CHECK(afterPortMove.kind == ConfigPathKind::Custom && PathsEqualIgnoreCase(afterPortMove.dirPath, customB));

            /* (6) SwitchConfigDirectory：Custom -> Portable（targetDir == exePort，清空指针） */
            cur.holdMs = 666;
            const SwitchConfigDirResult sw4 = SwitchConfigDirectory(exePort, appDir, sw3.loc.iniPath, exePort, false, cur, out);
            CHECK(sw4.ok && !sw4.loadedExisting && sw4.loc.kind == ConfigPathKind::Portable);
            CHECK(ConfigFileExistsInDir(exePort));
            CHECK(GetFileAttributesW(GetConfigPointerPath(appDir).c_str()) == INVALID_FILE_ATTRIBUTES);
            CHECK(ResolveConfigLocation(exePort, appDir).kind == ConfigPathKind::Portable);
            CHECK(LoadSettingsFromFile(exePort + L"\\CursorLock.ini").holdMs == 666);

            /* (6b) SwitchConfigDirectory：Portable -> Default（恢复默认并清理旧便携 INI）+ 同目录幂等 */
            cur.holdMs = 677;
            const SwitchConfigDirResult swPortDef = SwitchConfigDirectory(exePort, appDir, exePort + L"\\CursorLock.ini", L"", false, cur, out);
            CHECK(swPortDef.ok && !swPortDef.loadedExisting && swPortDef.loc.kind == ConfigPathKind::DefaultAppData);
            CHECK(!ConfigFileExistsInDir(exePort));
            CHECK(ResolveConfigLocation(exePort, appDir).kind == ConfigPathKind::DefaultAppData);
            const SwitchConfigDirResult swSame = SwitchConfigDirectory(exePort, appDir, swPortDef.loc.iniPath, L"", false, cur, out);
            CHECK(swSame.ok && !swSame.loadedExisting && swSame.loc.kind == ConfigPathKind::DefaultAppData);

            /* (7) 目标目录已存在 INI：loadIfTargetExists=true 载入；false 用当前配置覆盖 */
            CHECK(writeRaw(customEx + L"\\CursorLock.ini", "HoldMs=888\r\nKeywords=existingGame\r\n"));
            CHECK(ConfigFileExistsInDir(customEx));
            cur.holdMs = 111; cur.keywords = { L"localGame" };
            const SwitchConfigDirResult swLoad = SwitchConfigDirectory(exeClean, appDir, appDir + L"\\CursorLock.ini", customEx, true, cur, out);
            CHECK(swLoad.ok && swLoad.loadedExisting && swLoad.loc.kind == ConfigPathKind::Custom);
            CHECK(out.holdMs == 888 && out.keywords.size() == 1 && out.keywords[0] == L"existingGame");

            cur.holdMs = 999; cur.keywords = { L"overwriteGame" };
            const SwitchConfigDirResult swOver = SwitchConfigDirectory(exeClean, appDir, appDir + L"\\CursorLock.ini", customEx, false, cur, out);
            CHECK(swOver.ok && !swOver.loadedExisting && swOver.loc.kind == ConfigPathKind::Custom);
            CHECK(LoadSettingsFromFile(customEx + L"\\CursorLock.ini").holdMs == 999);

            /* (8) 不可写/非法目标：零状态修改，指针保持原样 */
            const SwitchConfigDirResult swBad1 = SwitchConfigDirectory(exeClean, appDir, swOver.loc.iniPath, blocker, false, cur, out);
            CHECK(!swBad1.ok);
            const SwitchConfigDirResult swBad2 = SwitchConfigDirectory(exeClean, appDir, swOver.loc.iniPath, L"?:\\invalid_dir\\sub", false, cur, out);
            CHECK(!swBad2.ok);
            CHECK(ResolveConfigLocation(exeClean, appDir).kind == ConfigPathKind::Custom);
            CHECK(PathsEqualIgnoreCase(ResolveConfigLocation(exeClean, appDir).dirPath, customEx));

            /* 清理全部临时目录与文件 */
            DeleteFileW((exePort + L"\\CursorLock.ini").c_str());
            DeleteFileW((appDir + L"\\CursorLock.ini").c_str());
            DeleteFileW((appDir + L"\\config_path.txt").c_str());
            DeleteFileW((customB + L"\\CursorLock.ini").c_str());
            DeleteFileW((customEx + L"\\CursorLock.ini").c_str());
            DeleteFileW(blocker.c_str());
            RemoveDirectoryW(exeClean.c_str());
            RemoveDirectoryW(exePort.c_str());
            RemoveDirectoryW(customB.c_str());
            RemoveDirectoryW(customEx.c_str());
            RemoveDirectoryW(appDir.c_str());
            RemoveDirectoryW((root + L"\\appdata").c_str());
            RemoveDirectoryW(root.c_str());
        }
    }
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    printf("CursorLock unit tests\n");
    printf("=====================\n");

    TestTrim();
    TestToLower();
    TestFileNameNoExt();
    TestParseJoin();
    TestNameMatches();
    TestIndexOfName();
    TestMergeSelection();
    TestHotkeyText();
    TestIsModifierVk();
    TestHotkeyCapture();
    TestHoldMsSetting();
    TestShouldApplyClip();
    TestUnlockSwitch();
    TestSettingsDefaults();
    TestSettingsParse();
    TestSettingsRoundTrip();
    TestPollIntervalSetting();

    TestGuidanceStates();
    TestGuidancePriority();
    TestGuidanceText();
    TestRiskyHotkey();
    TestSettingsOverflowAndWarnHotkey();
    TestUiStateLogic();
    TestPropertyInvariants();
    TestCfStartupAndHoldEscAndQuickLockRegressions();
    TestConfigIoAndHotkeyConflicts();

    printf("=====================\n");
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
