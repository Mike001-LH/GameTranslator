# 第三方开源组件与字体许可说明 (Third-Party Licenses)

GameTranslator 在不同引擎适配、字体回退与桌面界面中使用了以下遵循开源许可的第三方组件与字体，特此致谢并遵守其原始许可证要求：

## 1. 随补丁 / 程序分发的开源字体
| 字体名称 | 许可证 | 用途 |
| :--- | :--- | :--- |
| **Noto Sans CJK SC** (`NotoSansCJKsc-Regular.otf`, `NotoSansCJKsc-Bold.otf`, `NotoSansSC-Regular.ttf`) | **SIL Open Font License 1.1 (OFL-1.1)** | 默认中文回退字体（无缺字、免安装） |
| **Noto Serif JP** (`NotoSerifJP-Regular-cp932.ttf`) | **SIL Open Font License 1.1 (OFL-1.1)** | Flash / 衬线风格回退字体 |
| **Fusion Pixel Font** (`fusion-pixel-8px/10px/12px.ttf`) | **SIL Open Font License 1.1 (OFL-1.1)** | 像素风游戏（RPG / 像素 ADV）中文字体 |
| **IPAex Gothic** (`ipaexg.ttf`) | **IPA Font License Agreement v1.0** | WOLF RPG 引擎兼容字体 |

> 完整字体许可证原文随安装包一同分发（如 `字体许可证_NotoSansCJK-LICENSE.txt`）。

## 2. 内置或参考的开源库 / 逆向工具组件
| 组件 | 原作者 / 项目 | 许可证 | 说明 |
| :--- | :--- | :--- | :--- |
| **unrpyc** | Yuri K. Schlesner, CensoredUsername, Jackmcbarn | **MIT License** | Ren'Py `.rpyc` 脚本反编译 |
| **Bgi_asdis** | KlparetlR (`KlparetlR/Bgi_asdis`) | **MIT License** | BGI / Ethornell 脚本反汇编与回填 |
| **UberWolf (WolfCrypt)** | Sinflower | **MIT License** | WOLF RPG 加密算法参考与纯 Python 移植 |
| **wolf_rpg_formats** | djytw | **MIT License** | WOLF RPG 数据结构参考 |
| **construct** | Construct contributors | **MIT License** | 二进制结构声明式解析 |
| **funcy** | Alexander Schepanovski | **BSD-3-Clause** | 函数式辅助工具 |
| **loguru** | Delgan | **MIT License** | 日志库 |

## 3. 主要 Python 运行时依赖
- **PySide6 / Qt for Python** (LGPL-3.0, 动态链接)
- **Pillow** (HPND / MIT-CMU)
- **NumPy / SciPy / OpenCV** (BSD / Apache-2.0)
- **UnityPy** (MIT)
- **fontTools** (MIT)
- **zstandard** (BSD-3-Clause)
- **opencc-python-reimplemented** (Apache-2.0)
- **openpyxl / requests / certifi / python-dotenv** (MIT / Apache-2.0 / MPL-2.0 / BSD)

## 4. 明确未随闭源发布版分发的 GPL 组件
- **`pylivemaker` (GPL-3.0)**：**未包含**在本工具的闭源发布安装包与公开仓库中，以避免 GPL 协议冲突。
- **任何商业游戏字体（如微软雅黑、黑体、MS Gothic 等）及第三方闭源补丁二进制**：均**严禁**且**未包含**在任何发布包中。
