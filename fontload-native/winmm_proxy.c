/* GameTranslator：winmm.dll 代理（让玩家直接双击游戏原 exe 就能看到中文，不必用 GT_Launcher.exe）。
 *
 * 原理：Windows 加载 DLL 时先找 exe 所在文件夹，再找系统目录。把这个与系统同名的 winmm.dll
 * 放进游戏文件夹，游戏一启动就先加载它。它做两件事：
 *   1) 启动时从系统目录加载“真正的”winmm.dll，把每个导出函数的地址填进 g_winmm_real[]，
 *      本 DLL 导出的同名函数（见 winmm_stubs_*.S）只是 jmp 到那个地址——游戏用到的所有多媒体
 *      功能原样转发给系统，毫无差别。
 *   2) 从本 DLL 所在的文件夹加载 gt_font.dll（换字体那套），于是游戏显示中文。
 *
 * 只对“本来就会用到 winmm 的游戏”有效（绝大多数游戏都用它来计时/放声音，但不是全部）。
 * 用不到 winmm 的游戏，仍可用 GT_Launcher.exe。本 DLL 不改游戏文件、不碰任何加密。
 */
#include <windows.h>
#include "winmm_table.h"

void *g_winmm_real[GT_WINMM_COUNT];     /* 桩代码跳转用的函数指针表 */

static HMODULE g_real_winmm;
static HMODULE g_font;

static void load_real_winmm(void)
{
    WCHAR path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n > MAX_PATH - 12) return;
    lstrcatW(path, L"\\winmm.dll");
    g_real_winmm = LoadLibraryW(path);
    if (!g_real_winmm) return;
    for (int i = 0; i < GT_WINMM_COUNT; i++)
        g_winmm_real[i] = (void *)GetProcAddress(g_real_winmm, GT_WINMM_NAMES[i]);
}

static void load_font_dll(HINSTANCE self)
{
    /* 和本代理同一个文件夹里的 gt_font.dll（32 位游戏）或 gt_font64.dll（64 位游戏） */
    WCHAR dir[MAX_PATH];
    DWORD len = GetModuleFileNameW(self, dir, MAX_PATH);
    if (!len || len >= MAX_PATH) return;
    WCHAR *slash = wcsrchr(dir, L'\\');
    if (!slash) return;
    slash[1] = 0;
    lstrcatW(dir, sizeof(void *) == 8 ? L"gt_font64.dll" : L"gt_font.dll");
    g_font = LoadLibraryW(dir);        /* gt_font 自己会 DllMain 里装好钩子 */
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID res)
{
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        load_real_winmm();             /* 必须先于任何 winmm 调用：游戏代码要等本函数返回后才运行 */
        load_font_dll(inst);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_font) FreeLibrary(g_font);
        if (g_real_winmm) FreeLibrary(g_real_winmm);
    }
    return TRUE;
}
