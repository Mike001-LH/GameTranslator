# GameTranslator

**面向独立游戏与视觉小说（VN / Galgame / RPG / 独立游戏）的本地化翻译与封包重建工具**

[English README](README_EN.md) · [更新日志](CHANGELOG.md) · [安全与防误报说明](SECURITY.md) · [第三方开源致谢](THIRD_PARTY_LICENSES.md)

---

> **仓库说明**：本仓库为 **GameTranslator 公开分发与社区反馈仓库**（包含正式版安装包 Releases、文档、Issue 反馈区，以及可独立审计/复现编译的 [`fontload-native/`](fontload-native/) 原生字体加载器源码）。核心主程序暂以闭源内测方式提供，后续将视社区反馈决定长期发布模式。

---

## 核心特性

- **60+ 游戏引擎自动识别与原生封包重建**：拖入游戏文件夹即可自动识别引擎，直接提取脚本并重建原生封包或补丁包，**不修改原版游戏 EXE**，支持一键安装与一键还原。
- **内置字体体检与防 `口口口` 字体加载器**：
  - 自动分析游戏主程序（DirectWrite / GDI / Bitmap / SDF / TMP / RPG Maker / Godot / Unity 等）字体渲染链路，提前预警缺字风险；
  - 针对日系老引擎提供免改 EXE 的 `winmm.dll + gt_font.dll + GT_Launcher.exe` 字体加载器与 `Change_Font.bat` 一键换字体工具（附开源思源黑体，完整 C 源码已在 [`fontload-native/`](fontload-native/) 开源）。
- **省钱与高质量双保障**：
  - 原文精确去重、自动复用已有译文与外挂 JSON（支持 MTool / Translator++）、支持「补漏模式（修复旧汉化漏翻）」；
  - 支持 DeepSeek（含北京时间峰谷价自动估算）、Gemini、Sakura 本地模型、Ollama 本地离线模型；
  - 实时费用估算与单次预算上限熔断、断点续传、术语表、内置可视化翻译编辑器与未通过项定向重翻。
- **一站式六大工作台**：
  1. **翻译游戏**：单游戏自动识别、分析、翻译、生成补丁与一键安装/还原；
  2. **批量翻译**：多游戏队列顺序处理；
  3. **翻译文件**：直接翻译 MTool JSON / Translator++ Excel 表格；
  4. **漫画翻译**：跨页/竖排气泡 OCR、去字、排版与批量导出；
  5. **翻译文档 / 小说**：TXT / EPUB / DOCX 等长文本分块翻译；
  6. **字幕翻译**：SRT / ASS 字幕时间轴保真翻译。

---

## 支持的游戏引擎矩阵

| 分类 | 已支持引擎 / 格式 |
| :--- | :--- |
| **现代主流引擎** | **Unity**（Mono / IL2CPP / TextAsset / UnityFS / AssetBundle / 嵌入式字体重建）、**Godot**（PCK / `.tres` / `.scn` / 像素字体回退）、**Unreal Engine**（`.pak` / `.locres` / `.uasset` / `_P.pak` 补丁）、**GameMaker**（`data.win` / 字体与字库扩展）、**Construct 2 / 3**（流式 `c3ab` 大包 / HTML5 JSON）、**Clickteam Fusion 2.5 / MMF2**、**GDevelop**、**Electron / NW.js**（ASAR / i18n / Yofu / CoC2）、**Twine / SugarCube**、**Ink / Inkle**、**Adobe Flash / SWF**、**GZDoom** |
| **RPG / 战棋引擎** | **RPG Maker MV / MZ**、**RPG Maker XP / VX / VX Ace**（支持 `.rgssad` / `.rgss2a` / `.rgss3a` 封包）、**RPG Maker 2000 / 2003**、**WOLF RPG Editor**（含 Pro v3.3 加密封包与补漏模式）、**SRPG Studio**、**Pixel Game Maker MV** |
| **日系视觉小说 / ADV 引擎** | **Ren'Py**（`.rpa` / `.rpyc` / `.rpy`）、**Kirikiri / KAG**（XP3）、**TyranoBuilder / TyranoScript**、**SiglusEngine**（`Scene.pck` + `Gameexe.dat` 双向重建与角色同步）、**RealLive**（`Seen.txt`）、**BGI / Ethornell**、**CatSystem2**、**AdvHD / WillPlus**、**Escude / Astronauts**（`ESC-ARC2`）、**Silky's / AI6WIN**（`.mes` / `.arc`）、**AI5WIN**、**QLIE**、**Majiro**、**YU-RIS**、**Artemis**、**Valkyria**（ODN / SDT）、**Softpal**、**NScripter / ONScripter**、**Kaguya**（V1 / V2）、**Nekosdk**、**EAGLS**、**Bruns**、**DXA / DxLib**（含 DXA4）、**HSP3**、**PSB / KrkrZ**、**LiveMaker**、**Mutation**、**Marble**、**Megu**、**Cherry / GsWin3**、**AIL**、**Anim**、**Debonosu**、**Discovery**、**FFA System**、**MSC**、**NSystem**、**Puppet**、**Lust / SPT / Takeko** |
| **通用标准格式** | **GalTransl / SExtractor JSON**、**MTool JSON**、**Translator++ Excel**、标准表格模板 CSV |

---

## 下载与安装

前往右侧 **[Releases](../../releases)** 页面下载对应系统的正式成品包：

- **macOS (Apple Silicon / arm64)**：下载 `GameTranslator_*_Mac_arm64.zip`，解压后双击 `GameTranslator.app`。
  - *首次打开若提示“无法验证开发者”*：右键点击 `GameTranslator.app` → **打开**，或在终端执行 `xattr -cr /路径/GameTranslator.app`。
- **Windows (x64)**：下载 `GameTranslator_*_Windows_x64.zip`，解压至纯英文路径后双击 `GameTranslator.exe`。
  - *注意*：首次启动后在右上角 **设置** 中填入你自己的 API Key（DeepSeek / Gemini / 本地模型），所有密钥仅保存在你本机用户目录，绝不上传至任何第三方服务器。

### 可选扩展组件（按需下载）
为控制安装包体积，漫画 OCR / 语音识别 / 超分等大型本地模型组件不会预装在主包内；当你用到对应功能时，程序会在界面内自动提示并一键安装至用户数据目录。

---

## 常见问题（FAQ）

1. **Windows 杀毒软件提示 `GT_Launcher.exe` / `winmm.dll` / `gt_font.dll` 有风险？**
   这是外置 DLL 字体加载器的典型启发式误报。该字体加载器的**全部 C / 汇编源代码**已完整公开在本仓库 [`fontload-native/`](fontload-native/) 目录下，详见 [`SECURITY.md`](SECURITY.md)，你可以自行审计或用 `mingw-w64` / `zig cc` 复现编译。
2. **老版日系游戏打完补丁后黑屏或找不到封包？**
   许多老版 ANSI 引擎不支持含中文/日文的文件夹路径，请将整个游戏目录移动到纯英文短路径（例如 `C:\Games\MyGame`）后再运行。
3. **部分日系游戏提示 `This Game is Japan Only`（需要日语版 Windows）？**
   本工具坚持不篡改原版主程序 EXE；遇此类系统区域检测弹窗时，使用 **Locale Emulator**（右键 → 以 Japanese 运行）启动游戏或 `GT_Launcher.exe` 即可正常进入中文版。
4. **如何反馈 Bug 或申请新引擎支持？**
   请直接在本仓库提交 [Issue](../../issues/new/choose)，并尽量附上引擎类型、报错日志与（如涉及字体问题）游戏目录下生成的 `gt_font.log`。

---

## 免责声明

- 本工具为本地化辅助软件，**不包含、不分发任何受版权保护的游戏本体、脚本、商业字体或游戏资源**。
- 用户需自行拥有目标游戏的合法副本，并自行提供合规的翻译模型 API 密钥或本地模型。
- 请勿将本工具用于侵犯版权、绕过 DRM/防盗版机制或任何违反当地法律法规的用途。


---

## ❤️ 支持作者 / 请我喝杯咖啡

**GameTranslator** 是一款完全由个人利用业余时间独立打磨的免费工具。为了适配这 **65+ 个横跨二十多年的新老游戏引擎**，从寻找、购买测试样本，到一个个拆解封包、反复实机验证、修字体乱码和闪退 Bug，前前后后投入了大量的时间、精力，以及**数千元**的 API 测试费、正版测试样本与设备成本——目前工具本身与产出的补丁全部坚持**无偿分享**。

如果你觉得这款工具帮到了你，希望它未来能持续更新、适配更多冷门新老引擎、带来更好的汉化体验，同时也想给作者稍微回回血，欢迎随心打赏支持（**完全自愿，不打赏也能免费使用全部功能**）：

<p>
  <img src="donate.jpg" width="240" alt="微信赞赏码" />
</p>

每一份支持都会直接用于后续的新引擎适配、测试样本购置与维护升级，由衷感谢！🙏
