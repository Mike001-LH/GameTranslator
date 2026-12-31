#!/bin/sh
# 重新编译字体加载器（需要 mingw-w64 交叉编译器）。
# Linux/Mac:  apt install gcc-mingw-w64   或   brew install mingw-w64
# 产物复制到 ../bin/
set -e
cd "$(dirname "$0")"
OUT=../bin
mkdir -p "$OUT"

# winmm 代理的桩/导出表（从系统 libwinmm.a 自动生成，别手改生成物）
python3 gen_winmm.py

# 换字体 DLL（32/64）：优先 mingw-w64，缺失时自动回退 zig cc（零 CRT 依赖，纯 Win32）
ZIG_BIN=$(command -v zig 2>/dev/null || ([ -x "$HOME/.cache/gt_zig_013/zig" ] && echo "$HOME/.cache/gt_zig_013/zig") || true)
if command -v i686-w64-mingw32-gcc >/dev/null 2>&1; then
    i686-w64-mingw32-gcc   -O2 -Wall -fno-builtin -mno-stack-arg-probe -nostdlib -shared -s -Wl,--entry,_DllMain@12 -o "$OUT/gt_font.dll"    gt_font.c -lkernel32 -lgdi32 -luser32
    x86_64-w64-mingw32-gcc -O2 -Wall -fno-builtin -mno-stack-arg-probe -nostdlib -shared -s -Wl,--entry,DllMain     -o "$OUT/gt_font64.dll"  gt_font.c -lkernel32 -lgdi32 -luser32
elif [ -n "$ZIG_BIN" ]; then
    TMP_TLS=$(mktemp /tmp/gt_tls_XXXXXX.c)
    echo 'unsigned long _tls_index = 0;' > "$TMP_TLS"
    "$ZIG_BIN" cc -target x86-windows-gnu    -O2 -Wall -fno-builtin -mno-stack-arg-probe -c gt_font.c -o /tmp/gt_font32.o
    "$ZIG_BIN" cc -target x86-windows-gnu    -O2 -c "$TMP_TLS" -o /tmp/gt_tls32.o
    "$ZIG_BIN" cc -target x86-windows-gnu    -nostdlib -shared -s -Wl,--entry,DllMain@12 -o "$OUT/gt_font.dll"   /tmp/gt_font32.o /tmp/gt_tls32.o -lkernel32 -lgdi32 -luser32
    "$ZIG_BIN" cc -target x86_64-windows-gnu -O2 -Wall -fno-builtin -mno-stack-arg-probe -c gt_font.c -o /tmp/gt_font64.o
    "$ZIG_BIN" cc -target x86_64-windows-gnu -O2 -c "$TMP_TLS" -o /tmp/gt_tls64.o
    "$ZIG_BIN" cc -target x86_64-windows-gnu -nostdlib -shared -s -Wl,--entry,DllMain    -o "$OUT/gt_font64.dll" /tmp/gt_font64.o /tmp/gt_tls64.o -lkernel32 -lgdi32 -luser32
    rm -f "$TMP_TLS" /tmp/gt_font32.o /tmp/gt_tls32.o /tmp/gt_font64.o /tmp/gt_tls64.o
else
    echo "ERROR: need mingw-w64 or zig" >&2
    exit 1
fi

# 备用启动器（给用不到 winmm 的游戏）
i686-w64-mingw32-gcc   -O2 -Wall -municode -mwindows -static-libgcc -s -o "$OUT/GT_Launcher.exe"   launcher.c -lshell32
x86_64-w64-mingw32-gcc -O2 -Wall -municode -mwindows -static-libgcc -s -o "$OUT/GT_Launcher64.exe" launcher.c -lshell32

# winmm.dll 代理（直接双击游戏即可生效）：32 位存 winmm.dll，64 位存 winmm64.dll
i686-w64-mingw32-gcc   -O2 -shared -static-libgcc -s -o "$OUT/winmm.dll"   winmm_proxy.c winmm_stubs_i686.S   winmm_exports_i686.def   -lkernel32
x86_64-w64-mingw32-gcc -O2 -shared -static-libgcc -s -o "$OUT/winmm64.dll" winmm_proxy.c winmm_stubs_x86_64.S winmm_exports_x86_64.def -lkernel32

echo "已编译到 $OUT:"
ls -la "$OUT"
