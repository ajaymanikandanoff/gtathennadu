# 08 – Software Installation Report
Audit date: 2026-12-04. Method: read-only (registry, PATH). **Nothing was installed or changed.**

| Required tool | Status | Version found | Action needed |
|---|---|---|---|
| Epic Games Launcher | Installed | 1.3.210.0 | none |
| Unreal Engine 5 | **Not installed** (no UE entry; Epic folder exists only for the launcher) | – | Install via Epic Launcher, on D: |
| Visual Studio 2022 Community + "Game development with C++" workload | **Not found** | – | Install (needed for C++) |
| Windows 10/11 SDK | **Not found** (comes with the VS workload) | – | Installed with VS |
| Git | Installed | 2.56.0.4 | none |
| Git LFS | Installed | on PATH | run `git lfs install` at project setup |
| Blender | **Not found** | – | Install (free, official) |
| Krita | **Not found** | – | Install (free, official) |
| Audacity | **Not found** | – | Install (free, official) |
| VS Code | Installed | 1.149.0 | none |
| Antigravity | Installed | IDE 2.9.0 / app 2.36.0 | none |
| Python / Node | Installed (Python 3.14, Node) | – | optional helpers |
| winget | Available | – | can be used for official installs |

## Install log (2026-12-04, approved by user)
- Blender 5.3.0 – installed (winget, hash verified)
- Krita 5.3.5 – installed
- Audacity 4.0.2 – installed
- Visual Studio 2022 Community, C++ game workload – installed to D:\VS2022; MSVC 14.44.35207, Windows SDK 10.0.22621 and 10.0.26100 present
- Unreal Engine 5.8.4 (CL 58902052) – installed to D:\Epic\UE_5.8 via Epic Launcher (an earlier partial install on C: was removed at the user's request)
- Windows Smart App Control – turned **off by the user** (it blocked compiling C++ project code). It cannot be re-enabled without reinstalling Windows.
- Verified 2026-12-04: ThenMannEditor target compiles (MSVC 14.44, SDK 10.0.22621); headless editor loads the ThenMann module and exits cleanly.
- Note: free RAM is often under 4 GB with other apps open; close browsers/other apps before compiling or running the editor.

## Original proposed install list (needs your approval — nothing started)
Estimated disk: UE 5.x ≈ 50–60 GB (engine only, trim optional components), VS 2022 C++ game workload ≈ 15–25 GB, Blender ≈ 1 GB, Krita ≈ 0.5 GB, Audacity < 0.1 GB.
**Storage warning:** C: has only 29.7 GB free. Install UE and the project on **D: (228 GB free)**. VS installs partly to C: and may be tight; I'll check before installing.
Optional later: MetaHuman (inside UE/Epic), Fab/Quixel assets (licence-checked), Substance 3D Painter (paid — not planned).
