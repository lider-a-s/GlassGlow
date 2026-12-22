# 玻光 GlassGlow

Windows 11 液态玻璃效果：任务栏、通知中心、开始菜单、搜索与快捷设置。

[English](README.en.md)

![面板预览](docs/images/panel.png)
![任务栏预览](docs/images/taskbar.jpg)
![开始菜单预览](docs/images/start.jpg)
![通知与快捷设置预览](docs/images/shell.jpg)

> 预览图为早期版本界面示意。v0.1.2 起外观调整支持实时预览，卸载入口已移至“关于”页面，实际界面以当前版本为准。

## 功能
- 任务栏液态玻璃与悬停水滴，支持任务栏自动隐藏；悬停水滴跟随与淡出已精修，静止时玻璃不消失
- 通知中心 / 开始菜单 / 搜索 / 快捷设置玻璃
- 中文设置面板，每个效果可单独开关，外观调整实时预览
- 文字清晰度可调，低占用固定深色层；内存占用约 73 MB（此前约 236 MB）
- PowerShell 自检，帮助确认安装与运行环境
- 卸载入口位于“关于”页面
- 无遥测，不收集数据

## 要求
- Windows 11 x64（23H2 / 24H2 / 25H2；26H2 需管理员权限）
- PowerShell 7

## 状态
正式版本 0.1.2。

已知问题：Windows 11 26H2 上需要管理员权限，否则任务栏玻璃效果可能回退为原生效果。

## 许可
基于 [liquid-glass-windows](https://github.com/Septuagint0201/liquid-glass-windows) 改造，MIT 协议，见 [LICENSE](LICENSE)。

## 安装
从 [Releases](https://github.com/lider-a-s/GlassGlow/releases) 下载 `GlassGlow-v0.1.2.zip`，解压后运行 `GlassGlow.exe`。需先装 PowerShell 7。

## 从源码构建
见 [docs/building.md](docs/building.md)。
