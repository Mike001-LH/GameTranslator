# fontload-native（开源原生字体加载器源码）

本目录公开了 GameTranslator 补丁所附带的 Windows 字体加载器的**全部 C / 汇编源代码**（采用 **MIT License**），用于公开审计、证明无毒及支持开发者自行复现编译。

## 文件说明

| 文件 | 作用 |
| :--- | :--- |
| `gt_font.c` | 核心字体加载与绘制 Hook DLL（32/64 位）：读取同目录 `gt_font.ini` 和 `gt_fontmap.bin`，通过 GDI 钩子替换中文字体并按需还原 CP932 借位字 |
| `winmm_proxy.c` | 轻量 `winmm.dll` 代理：透明转发全部 Windows 多媒体 API 至系统原生 `winmm.dll`，并在 `DllMain` 阶段加载 `gt_font.dll` |
| `gen_winmm.py` | 自动生成 `winmm` 转发桩（`.S`）与导出表（`.def`）的辅助脚本 |
| `winmm_exports_*.def` / `winmm_stubs_*.S` / `winmm_table.h` | `gen_winmm.py` 生成的 32/64 位 `winmm.dll` 导出定义与跳转表 |
| `launcher.c` | 通用启动器 `GT_Launcher.exe` / `GT_Launcher64.exe`：适用于不加载 `winmm.dll` 的老游戏，创建挂起进程载入 `gt_font.dll` 后恢复运行 |
| `selftest.c` | 最小自测程序，用于验证字体加载器工作状态 |
| `build.sh` | 一键交叉编译脚本（支持 `mingw-w64` 或 `zig cc`） |

## 自行复现编译

在 macOS / Linux 上安装 `mingw-w64`（例如 `brew install mingw-w64` 或 `apt install gcc-mingw-w64`）：

```bash
cd fontload-native
sh build.sh
```

编译产物会输出到上级 `bin/` 目录：`gt_font.dll`、`gt_font64.dll`、`winmm.dll`、`winmm64.dll`、`GT_Launcher.exe`、`GT_Launcher64.exe`。
