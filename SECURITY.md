# 安全与杀软误报说明 (Security & Transparency)

## 1. 隐私与 API 密钥安全
- GameTranslator 是纯本地桌面程序，**不含遥测、不含后台上报、不含广告或矿机组件**。
- 你配置的 DeepSeek / Gemini / 本地模型 API Key 仅保存在本机用户数据目录中，仅在执行翻译时直接请求你选择的模型供应商接口。

## 2. 为何部分杀软可能对 `winmm.dll` / `gt_font.dll` / `GT_Launcher.exe` 误报？
在为不支持中文的老版日系 Windows 游戏生成补丁时，为了**不修改原版游戏 EXE**，补丁会附带一套外置字体加载器：
- `winmm.dll`：标准 Windows 多媒体 DLL 代理，原样转发所有 `winmm` API 到系统目录的 `C:\Windows\System32\winmm.dll`（或 `SysWOW64\winmm.dll`），仅在启动时顺带加载 `gt_font.dll`。
- `gt_font.dll` / `gt_font64.dll`：仅 Hook GDI 字体创建与文本绘制接口（如 `CreateFontIndirectA/W`、`TextOutA/W`、`GetGlyphOutlineA/W`），将游戏请求的日文字体替换为中文字体（如黑体 / 思源黑体），并在需要时把 CP932 借位字还原为对应中文码点。
- `GT_Launcher.exe` / `GT_Launcher64.exe`：通用启动器，适用于不导入 `winmm.dll` 的老游戏，启动游戏进程并载入 `gt_font.dll`。

由于“DLL 代理 + 进程内 API Hook”在行为特征上与某些安全软件的通用启发式规则重合，Windows Defender 或部分国产杀软可能会报 `Trojan:Win32/...` 或 `HackTool` 类误报。

### 如何验证清白？
1. **公开全部源码**：该加载器的全部 C / 汇编源代码已完整放在本仓库 [`fontload-native/`](fontload-native/) 目录（MIT 许可），代码简短清晰，无任何网络请求、注册表持久化或磁盘破坏逻辑。
2. **可自行复现编译**：在 macOS / Linux 下安装 `mingw-w64`（或 `zig`），进入 `fontload-native/` 执行 `sh build.sh` 即可独立编译出 `gt_font.dll`、`winmm.dll`、`GT_Launcher.exe` 替换补丁内的同名文件。
3. **校对 Release 哈希**：每次正式发布都会在 Release 页面公布压缩包的 `SHA-256` 校验值，请只从本仓库官方 Releases 下载。

## 3. 安全漏洞反馈
如果你发现任何安全隐患或异常行为，请通过本仓库 [Issues](../../issues) 反馈，我们将第一时间核查处理。
