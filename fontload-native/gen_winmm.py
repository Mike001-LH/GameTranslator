#!/usr/bin/env python3
"""从 mingw 的 libwinmm.a 导出表生成 winmm.dll 代理的桩代码。
生成物：winmm_exports_<arch>.def（导出名）、winmm_stubs_<arch>.S（跳转桩）、winmm_table.h（函数名表）。
代理原理：每个导出函数 jmp 到运行时填好的指针（指向系统真正的 winmm.<同名函数>），参数原样传递，
调用约定无关（纯尾调用）。加载时顺带把 gt_font.dll 装进游戏进程。"""
import subprocess, sys

def exports(arch):
    lib = f'/usr/{arch}-w64-mingw32/lib/libwinmm.a'
    out = subprocess.check_output([f'{arch}-w64-mingw32-nm', lib], text=True, stderr=subprocess.DEVNULL)
    names = set()
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[1] == 'T':
            n = parts[2]
            if n.startswith('__imp_'): continue
            if arch == 'i686' and n.startswith('_'): n = n[1:]
            n = n.split('@')[0]                 # 去掉 stdcall 的 @N
            if n and not n.startswith('.'): names.add(n)
    return sorted(names)

# 两种架构导出名的并集，保证哪个游戏需要哪个都在
all_names = sorted(set(exports('i686')) | set(exports('x86_64')))

with open('winmm_table.h', 'w') as f:
    f.write('/* 自动生成：winmm 代理要转发的函数名。别手改，改 gen_winmm.py。 */\n')
    f.write(f'#define GT_WINMM_COUNT {len(all_names)}\n')
    f.write('static const char *const GT_WINMM_NAMES[GT_WINMM_COUNT] = {\n')
    for n in all_names: f.write(f'    "{n}",\n')
    f.write('};\n')

for arch in ('i686', 'x86_64'):
    ptr = 8 if arch == 'x86_64' else 4
    with open(f'winmm_exports_{arch}.def', 'w') as f:
        f.write('LIBRARY winmm\nEXPORTS\n')
        for n in all_names: f.write(f'    {n}=gt_stub_{n}\n')
    with open(f'winmm_stubs_{arch}.S', 'w') as f:
        f.write('/* 自动生成：每个导出函数跳到 g_winmm_real[i]（指向真 winmm 的同名函数）。 */\n')
        f.write('.text\n')
        for i, n in enumerate(all_names):
            off = i * ptr
            if arch == 'x86_64':
                f.write(f'.globl gt_stub_{n}\ngt_stub_{n}:\n    jmp *g_winmm_real+{off}(%rip)\n')
            else:
                f.write(f'.globl _gt_stub_{n}\n_gt_stub_{n}:\n    jmp *(_g_winmm_real+{off})\n')
print(f'生成 {len(all_names)} 个导出')
