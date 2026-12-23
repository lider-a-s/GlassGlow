# STEP 1 Fork Notes (`myglass`)

Placeholder fork created from `D:\textd\liquid-glass\source` into `D:\textd\myglass`.
No build, run, install, or elevation performed.

## License
- Original MIT License preserved in `LICENSE`: `Copyright (c) 2026 Septuagint`.
- Original notices preserved in `THIRD-PARTY-NOTICES.txt`.

## Exclusions Applied During Copy
- `.git` (absent in source; excluded explicitly)
- `mods\liquid-glass-dwm\pins` (excluded; contains dev-only symbol/module fetch scripts)
- `*.zip`, `report*.txt`, `dumps`, `*.dmp`, build outputs (`out\`, `build\`)

## Modifications Made in This Fork

### 1. DWM Module: Kept in Tree, DEFAULT OFF
No install path enables DWM, creates the scheduled task, requests elevation, or autostarts DWM unless explicitly opted in by the user later.

Toggle points (all default OFF):
- `mods\liquid-glass-dwm\adapter\dwm_startup.ps1`
  - Line 20: `[switch]$EnableDwm` parameter added (default `$false`).
  - Line 31: `Get-TitleBars` returns `'off'` unless `dwm-title-bars.txt` explicitly equals `'on'`.
  - Line 98: `Get-DwmSwitch` returns `'off'` unless `dwm.txt` explicitly equals `'on'`.
  - Line 221: `Install-LgDwm` throws unless `-EnableDwm` is explicitly passed.
- `mods\liquid-glass-taskbar\runtime\startup.ps1`
  - Line 44: `[switch]$AllowDwmFakeGlass` (default `$false`).
  - Lines 279-283: DWM install/elevation runs only when `-AllowDwmFakeGlass` is explicitly set; now also forwards `-EnableDwm`.
- `mods\liquid-glass-taskbar\runtime\style.ps1`
  - Lines 201-202: status output `$dwmNow` / `$titleNow` default to `'off'` unless the switch file explicitly equals `'on'`.
- `mods\liquid-glass-panel\panel\panel.cpp`
  - Lines 324-325: `s.dwm_on` / `s.title_bars` default to `false` unless the file explicitly contains `"on"` and not `"off"`.
  - Lines 718, 722: `act_setup` passes `-AllowDwmFakeGlass` only when `flag(L"dwm")` is set.
- `mods\liquid-glass-panel\panel\window.hpp`
  - Line 333: `ConsentDwm` checkbox is unchecked by default (no `IsChecked="True"`).

To opt in to DWM later: explicitly pass `-AllowDwmFakeGlass -DwmDirectory <build>` to `startup.ps1 -Action install` (which passes `-EnableDwm` to `dwm_startup.ps1 -Action install`), or check `ConsentDwm` in the panel setup UI, and write `on` to `%LOCALAPPDATA%\LiquidGlass\dwm.txt` (and optionally `dwm-title-bars.txt`).

### 2. Removed `streaming_detectors` / WinHTTP References
- `mods\liquid-glass-taskbar\runtime\build.ps1`: removed `-OwnerDetectors`, `-NoLocalDetectors`, `streaming_detectors.local.hpp` probe, `-DLG_RUNTIME_LOCAL_DETECTORS`, and `-lwinhttp`/`-lpdh` linkage; `local_detectors=$false` in `build.json`.
- `mods\liquid-glass-taskbar\runtime\capture_watch.hpp`: removed `#include "streaming_detectors.local.hpp"` and `LG_RUNTIME_LOCAL_DETECTORS` blocks; `streaming()` always returns `false`.
- `mods\liquid-glass-taskbar\runtime\runtime.hpp`: removed `#if defined(LG_RUNTIME_LOCAL_DETECTORS)` block.
- `tools\release\build.ps1` & `tools\release\verify-build.ps1`: removed `-NoLocalDetectors` switch passed to `build.ps1`.

### 3. Explorer Minidump Writing: Default OFF
- `mods\liquid-glass-taskbar\runtime\session_host.cpp`:
  - `#include <dbghelp.h>` guarded by `#if defined(LG_ENABLE_HANG_DUMP)`.
  - `write_hang_dump()` guarded by `#if !defined(LG_ENABLE_HANG_DUMP)` (returns `L"no dump: disabled in this build (default off; define LG_ENABLE_HANG_DUMP to enable)"`).
  - Default builds do not load `dbghelp.dll`, do not call `MiniDumpWriteDump`, do not open `explorer.exe` with `PROCESS_VM_READ`, and do not create `%LOCALAPPDATA%\LiquidGlass\dumps\`.

## Inventory

### Modules (`mods\`)
| Module | Purpose | Primary Entry Points |
|---|---|---|
| `mods\liquid-glass-taskbar` | Core taskbar & Explorer shell surfaces glass (`taskbar_runtime.dll` loaded into `explorer.exe` via `InitializeXamlDiagnosticsEx`), session controller (`session_host.exe`), always-on keeper, sign-in launcher, style/surface CLI. | `runtime\session_host.cpp`, `runtime\runtime_diagnostics.cpp`, `runtime\always_on.ps1`, `runtime\startup.ps1`, `runtime\style.ps1`, `runtime\run.ps1` |
| `mods\liquid-glass-start-menu` | Shell flyout glass (`shell_glass_tap.dll` loaded into `StartMenuExperienceHost.exe`, `SearchHost.exe`, `ShellExperienceHost.exe`, `ShellHost.exe` via `InitializeXamlDiagnosticsEx`), out-of-process capture host (`shell_glass_host.exe`), supervisor & AppContainer ACL script. | `runtime\shell_glass_host.cpp`, `runtime\shell_glass_tap.cpp`, `runtime\shell_glass.ps1`, `runtime\grant_access.ps1` |
| `mods\liquid-glass-dwm` | Optional DWM Acrylic reshading ("fake glass") — **DEFAULT OFF**. Elevated injector (`lg_dwm_launcher.exe`), DWM inline-hook adapter (`lg_dwm_adapter.dll`), backdrop attribute helper (`lg_backdrop_helper.exe`), task installer (`dwm_startup.ps1`). (`pins\` excluded from fork.) | `adapter\launcher.cpp`, `adapter\adapter.cpp`, `adapter\backdrop_helper.cpp`, `adapter\dwm_startup.ps1` |
| `mods\liquid-glass-panel` | Win32/XAML tray panel & settings window (`GlassGlow.exe`). Orchestrates scripts and `session_host.exe`; injects nothing directly. | `panel\panel.cpp`, `panel\window.hpp` |

### Core Libraries & Support
- `src\core\` — shared glass material logic (`material.cpp`).
- `src\renderer\` — GPU/CPU renderer pipeline, D3D11 backend, graph, dual Kawase blur, embedded shaders.
- `src\harness\` — standalone harness & Windows live probe.
- `shaders\` — shared HLSL shaders.
- `include\liquid_glass\` — public headers (`core`, `platform/windows`, `renderer`, `validation`).
- `tests\` — C++ unit tests and PowerShell runtime/policy test scripts.
- `tools\toolchain.ps1` — locates clang (`x86_64-w64-windows-gnu`) and Windows SDK `fxc.exe`.

### Build Scripts
| Script | What It Does |
|---|---|
| `mods\liquid-glass-taskbar\runtime\build.ps1` | Compiles taskbar shaders via `fxc.exe`, builds `taskbar_runtime.dll` (and optional `owned_runtime.dll`) and `session_host.exe` into `out\verify\taskbar-runtime\<stamp>`. |
| `mods\liquid-glass-start-menu\runtime\build.ps1` | Builds `shell_glass_tap.dll` and `shell_glass_host.exe` against a `-RuntimeBuild` folder into `out\verify\shell-glass\<stamp>` and grants AppContainer read/execute ACLs. |
| `mods\liquid-glass-dwm\adapter\build.ps1` | Compiles DWM shaders (`ps_4_0`) and builds `lg_dwm_adapter.dll`, `lg_dwm_launcher.exe`, and `lg_backdrop_helper.exe` into `out\m6\build\<stamp>`. (Kept in tree; not installed or enabled by default.) |
| `mods\liquid-glass-panel\build.ps1` | Embeds manifest `.res` and builds `GlassGlow.exe` into `out\verify\panel\<stamp>`. |
| `tools\release\build.ps1` | Orchestrates all four module builds, checks notices/SBOM/manifest, and packages a release zip. |
| `tools\release\verify-build.ps1` | Rebuilds all four modules from source and compares binary SHA-256 hashes against a release `manifest.json`. |
