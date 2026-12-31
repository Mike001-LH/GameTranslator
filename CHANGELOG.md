# 更新日志 (Changelog)

## v4.9.9.0 (2026-12-30) — 首个公开内测版

### 新增与重点升级
- **SiglusEngine 完整支持**：原生解析并重建 `Scene.pck`（62+ 场景实测通过）与 `Gameexe.dat`，支持无依赖静态提取 16 字节 `exe_key`、字节码级操作码精准分类（自动避开 BGM 键名与振假名 Ruby）、`#NAMAE`/`#CHRKOE` 角色名自动同步，以及免改 EXE 的原生 UTF-16LE 字体加载。
- **Silky's Plus / AI6WIN 升级**：完整支持 `0x0A -> 0x0B` 重定位、LZSS 压缩与 `data.arc` 内置中文零成本预填。
- **WOLF RPG Editor Pro v3.3 升级**：纯 Python 完整支持 Pro v3.3 加密封包、修复 `0xCA` 指令尾长与 `PATH` 反斜杠转义，新增补漏模式（保留老汉化已有译文、仅补翻漏翻句与像素字库检查）。
- **Clickteam Fusion 2.5 / Construct 3 / Unreal / Godot 实机加固**：
  - Construct 3 `c3ab` 改为流式 O(1) 内存重建（GB 级大包秒级写回、媒体逐字节无损）；
  - Clickteam Fusion 2.5 完整兼容真实 `ObjectCommon` `TEXT` 段落头与安全偏移重算；
  - GameMaker 自动扩展全角中文标点字库范围；
  - 单层嵌套游戏目录自动解包识别。
- **字体体检与跨平台打包**：
  - 启动/分析时自动体检游戏主程序字体渲染链路，提前预警 `口口口` 缺字风险；
  - 冻结发布版支持在隔离用户目录按需一键安装可选重型组件（无需重启）。
- **跨页漫画翻译优化**：支持超高分辨率跨页漫画气泡识别、排版防出框与字号自适应。
