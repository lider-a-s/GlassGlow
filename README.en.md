# GlassGlow

Liquid glass for Windows 11: taskbar, notifications, Start, Search and Quick Settings.

[中文](README.md)

![Taskbar droplet](docs/images/preview-taskbar-droplet.jpg)
![Droplet](docs/images/preview-droplet.jpg)
![Appearance preview](docs/images/preview-appearance.jpg)

## Features
- Liquid-glass taskbar with hover droplet and auto-hide support
- Glass notifications, Start, Search and Quick Settings
- Chinese settings panel, per-surface toggles
- Adjustable text clarity with a low-overhead fixed tint
- No telemetry, no data collection

## Requirements
- Windows 11 x64 (23H2 / 24H2 / 25H2)
- PowerShell 7

## Status
Early release 0.1.0. Known issues: hover droplet may stop following, auto-hide transition is not fully smooth, shell surfaces can lag while switching.

Known limitation: On Windows 26H2, taskbar glass may need to run as administrator; otherwise it falls back to the native appearance.

## License
Based on [liquid-glass-windows](https://github.com/Septuagint0201/liquid-glass-windows), MIT licensed. See [LICENSE](LICENSE).

## Install
Download the zip from [Releases](https://github.com/lider-a-s/GlassGlow/releases), extract, run `lg_panel.exe`. PowerShell 7 required.

## Build from source
See [docs/building.md](docs/building.md).
