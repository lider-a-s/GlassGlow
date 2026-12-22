# 玻光 GlassGlow

Windows 11 液态玻璃效果：任务栏、通知中心、开始菜单、搜索与快捷设置。

[English](README.en.md)

![面板预览](docs/images/panel.png)
![任务栏预览](docs/images/taskbar.jpg)
![开始菜单预览](docs/images/start.jpg)
![通知与快捷设置预览](docs/images/shell.jpg)

## 功能
- 任务栏液态玻璃与悬停水滴，支持任务栏自动隐藏
- 通知中心 / 开始菜单 / 搜索 / 快捷设置玻璃
- 中文设置面板，每个效果可单独开关
- 文字清晰度可调，低占用固定深色层
- 无遥测，不收集数据

## 要求
- Windows 11 x64（23H2 / 24H2 / 25H2）
- PowerShell 7

## 状态
初步版本 0.1.0。已知问题：悬停水滴偶尔不跟随、自动隐藏过渡不够流畅、外壳切换时渲染有延迟。

已知限制：Windows 26H2 上任务栏玻璃效果可能需要以管理员身份运行，否则将回退为原生效果。

## 许可
基于 [liquid-glass-windows](https://github.com/Septuagint0201/liquid-glass-windows) 改造，MIT 协议，见 [LICENSE](LICENSE)。

## 安装
从 [Releases](https://github.com/lider-a-s/GlassGlow/releases) 下载 zip，解压后运行 `lg_panel.exe`。需先装 PowerShell 7。

## 从源码构建
见 [docs/building.md](docs/building.md)。
