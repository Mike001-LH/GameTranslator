/*
 * GT_Launcher.exe — GameTranslator 字体加载器的启动器
 *
 * 放在游戏目录里，代替原来的 exe 启动游戏：
 *   1. 按 gt_font.ini 的 [launcher] Exe= 找到游戏 exe（没写就找 BGI.exe / 目录里唯一的 exe）
 *   2. 判断游戏是 32 位还是 64 位；和自己不一样就转交给另一个启动器
 *   3. 挂起方式启动游戏 → 把 gt_font(64).dll 加载进游戏进程 → 恢复运行
 * 不修改游戏的任何文件。
 */
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>

#ifdef _WIN64
#define MY_BITS 64
#define MY_DLL   L"gt_font64.dll"
#define OTHER_LAUNCHER L"GT_Launcher.exe"
#else
#define MY_BITS 32
#define MY_DLL   L"gt_font.dll"
#define OTHER_LAUNCHER L"GT_Launcher64.exe"
#endif

static WCHAR g_dir[MAX_PATH];

static void fail(const WCHAR *msg)
{
    MessageBoxW(NULL, msg, L"GameTranslator 字体加载器", MB_ICONERROR | MB_OK);
}

static int exists(const WCHAR *p)
{
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int is_launcher(const WCHAR *name)
{
    return _wcsnicmp(name, L"GT_Launcher", 11) == 0;
}

/* 找游戏 exe：ini 指定 > BGI.exe > 目录里唯一的其它 exe */
static int find_game(WCHAR *out)
{
    WCHAR ini[MAX_PATH], v[MAX_PATH];
    lstrcpyW(ini, g_dir); lstrcatW(ini, L"gt_font.ini");
    GetPrivateProfileStringW(L"launcher", L"Exe", L"", v, MAX_PATH, ini);
    if (v[0]) {
        lstrcpyW(out, g_dir); lstrcatW(out, v);
        return exists(out);
    }
    lstrcpyW(out, g_dir); lstrcatW(out, L"BGI.exe");
    if (exists(out)) return 1;
    WCHAR pat[MAX_PATH], only[MAX_PATH] = L"";
    int count = 0;
    lstrcpyW(pat, g_dir); lstrcatW(pat, L"*.exe");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!is_launcher(fd.cFileName) && _wcsnicmp(fd.cFileName, L"unins", 5)) {
                lstrcpyW(only, fd.cFileName);
                count++;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (count == 1) { lstrcpyW(out, g_dir); lstrcatW(out, only); return 1; }
    return 0;
}

/* 启动器自己的命令行参数（去掉第一个：启动器路径），原样转给游戏 */
static const WCHAR *passthrough_args(void)
{
    const WCHAR *c = GetCommandLineW();
    if (*c == L'"') { c++; while (*c && *c != L'"') c++; if (*c) c++; }
    else { while (*c && *c != L' ' && *c != L'\t') c++; }
    while (*c == L' ' || *c == L'\t') c++;
    return c;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show)
{
    (void)inst; (void)prev; (void)cmd; (void)show;
    GetModuleFileNameW(NULL, g_dir, MAX_PATH);
    WCHAR *slash = wcsrchr(g_dir, L'\\');
    if (slash) slash[1] = 0;

    WCHAR game[MAX_PATH];
    if (!find_game(game)) {
        fail(L"找不到游戏 exe。\n\n请把 GT_Launcher 放进游戏目录，或在 gt_font.ini 的 [launcher] 下写 Exe=游戏.exe");
        return 1;
    }

    /* 位数不同 → 交给另一个启动器 */
    DWORD bt = 0;
    if (GetBinaryTypeW(game, &bt)) {
        int game64 = (bt == SCS_64BIT_BINARY);
        if (game64 != (MY_BITS == 64)) {
            WCHAR other[MAX_PATH];
            lstrcpyW(other, g_dir); lstrcatW(other, OTHER_LAUNCHER);
            if (!exists(other)) { fail(L"游戏和启动器的位数不一样，而且找不到另一个启动器（GT_Launcher.exe / GT_Launcher64.exe）。"); return 1; }
            ShellExecuteW(NULL, L"open", other, passthrough_args(), g_dir, SW_SHOWNORMAL);
            return 0;
        }
    }

    WCHAR dll[MAX_PATH];
    lstrcpyW(dll, g_dir); lstrcatW(dll, MY_DLL);
    if (!exists(dll)) { fail(L"找不到字体加载器 " MY_DLL L"，请确认它和启动器在同一个文件夹。"); return 1; }

    /* 命令行："游戏.exe" 参数 */
    static WCHAR cmdline[4096];
    lstrcpyW(cmdline, L"\"");
    lstrcatW(cmdline, game);
    lstrcatW(cmdline, L"\" ");
    lstrcatW(cmdline, passthrough_args());

    WCHAR gamedir[MAX_PATH];
    lstrcpyW(gamedir, game);
    WCHAR *gs = wcsrchr(gamedir, L'\\');
    if (gs) gs[1] = 0;

    STARTUPINFOW si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    ZeroMemory(&pi, sizeof pi);
    if (!CreateProcessW(game, cmdline, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, gamedir, &si, &pi)) {
        fail(L"启动游戏失败。");
        return 1;
    }

    /* 在游戏进程里调 LoadLibraryW(dll 路径) */
    SIZE_T size = (lstrlenW(dll) + 1) * sizeof(WCHAR);
    LPVOID mem = VirtualAllocEx(pi.hProcess, NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    BOOL ok = FALSE;
    if (mem && WriteProcessMemory(pi.hProcess, mem, dll, size, NULL)) {
        LPTHREAD_START_ROUTINE ll =
            (LPTHREAD_START_ROUTINE)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
        HANDLE th = CreateRemoteThread(pi.hProcess, NULL, 0, ll, mem, 0, NULL);
        if (th) {
            if (WaitForSingleObject(th, 20000) == WAIT_OBJECT_0) {
                DWORD code = 0;
                GetExitCodeThread(th, &code);
                ok = code != 0;                      /* 0 = LoadLibrary 失败 */
            }
            CloseHandle(th);
        }
    }
    if (mem) VirtualFreeEx(pi.hProcess, mem, 0, MEM_RELEASE);

    if (!ok) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        fail(L"字体加载器没能加载进游戏（可能被杀毒软件拦截）。\n\n游戏没有启动。可以把游戏目录加入杀毒软件白名单后再试。");
        return 1;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
