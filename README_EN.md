# GameTranslator

**All-in-One Game Localization, Asset Rebuilding & Media Translation Suite (60+ Engines)**

[中文说明 (README.md)](README.md) · [Changelog](CHANGELOG.md) · [Security & Antivirus FAQ](SECURITY.md) · [Third-Party Licenses](THIRD_PARTY_LICENSES.md)

---

> **Repository Scope**: This is the official **public distribution & community repository** for GameTranslator. Prebuilt desktop releases are published under [Releases](../../releases), community feedback is tracked in [Issues](../../issues), and the complete C/assembly source code for the Windows font loader (`gt_font.dll`, `winmm.dll`, `GT_Launcher.exe`) is published in [`fontload-native/`](fontload-native/) under the MIT License for full transparency and reproducible verification.

## Highlights

- **60+ Game Engines Auto-Detected & Repacked**: Drag and drop a game folder to auto-detect the engine, extract dialogue/UI/choices, translate with LLM or local models, and rebuild clean native patches—**without modifying original game executables**.
  - **Modern engines**: Unity (Mono/IL2CPP/UnityFS), Godot (PCK), Unreal Engine (`.pak`/`.locres`/`.uasset`), GameMaker (`data.win`), Construct 2/3 (streaming `c3ab`), Clickteam Fusion 2.5, GDevelop, Electron/NW.js, Twine, Ink, Flash/SWF, GZDoom.
  - **RPG & SRPG engines**: RPG Maker MV/MZ/XP/VX/VX Ace/2000/2003, WOLF RPG Editor (incl. Pro v3.3), SRPG Studio, Pixel Game Maker MV.
  - **Visual Novel / ADV engines**: Ren'Py, Kirikiri/KAG (XP3), TyranoScript, SiglusEngine (`Scene.pck` + `Gameexe.dat`), RealLive, BGI/Ethornell, CatSystem2, AdvHD, Escude (`ESC-ARC2`), Silky's/AI6WIN, AI5WIN, QLIE, Majiro, YU-RIS, Artemis, Valkyria, Softpal, NScripter, Kaguya, DXA/DxLib, HSP3, PSB, and more.
- **Built-In Font Audit & Open-Source Font Loader**: Detects CJK glyph/rendering risks before patching and bundles an auditable, zero-EXE-patch GDI font hook (`fontload-native/`) with Noto Sans CJK SC and a one-click `Change_Font.bat` utility.
- **Cost Controls & Full Workflow**: Exact deduplication, MTool/Translator++ reuse, gap-filling mode, real-time budget cap, checkpoint resume, built-in translation editor, plus dedicated tabs for **Batch Translation**, **Manga OCR**, **Documents/Novels**, and **Subtitles (SRT/ASS)**.
- **Providers**: DeepSeek, Google Gemini, Sakura LLM, and local offline Ollama models.

## Download

Grab the latest prebuilt release from **[GitHub Releases](../../releases)**:
- **macOS (Apple Silicon / arm64)**: `GameTranslator_*_Mac_arm64.zip`
- **Windows (x64)**: `GameTranslator_*_Windows_x64.zip`

Verify checksums against the SHA-256 hashes listed in each release note.

## Disclaimer

GameTranslator is a localization utility and ships **no copyrighted game assets, scripts, or proprietary fonts**. Users must supply their own legally obtained game files and API keys/local models. Do not use this software to infringe copyrights or bypass DRM.
