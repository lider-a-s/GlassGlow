<img width="952" height="920" alt="屏幕截图 2026-12-22 214715" src="https://github.com/user-attachments/assets/f9edf9d5-5220-410e-801c-e72f76b12bc4" /># 玻光 GlassGlow

Windows 11 任务栏，通知等液态玻璃效果

[English](README.en.md)

![任务栏水滴跟随](docs/images/preview-taskbar-droplet.jpg)
![水滴跟随](docs/images/preview-droplet.jpg)
![外观实时预览](docs/images/preview-appearance.jpg)
![外观实时预览]<img width="952" height="920" alt="屏幕截图 2026-12-22 214715" src="https://github.com/user-attachments/assets/b0835cb3-a5aa-4a27-b536-d00af231291e" />


## 功能
- 任务栏液态玻璃与悬停水滴，支持任务栏自动隐藏
- 文字背景默认糊化这样可以清楚的看清白色字体的信息
- 通知中心 / 开始菜单 / 搜索 / 快捷设置玻璃
- 中文设置面板，每个效果可单独开关，外观调整实时预览
- 文字清晰度可调，低占用固定深色层；内存占用约 73 MB（此前约 236 MB）
- PowerShell 自检，帮助确认安装与运行环境
- 卸载入口位于“关于”页面
## 缺陷
-在开启窗口最大化时，水滴会以点开方式存在，仍是不美观
-通知栏等处点开时有渲染延迟
-水滴边缘抗锯齿有时无法完美达成目标；
## 要求
- Windows 11 x64（23H2 / 24H2 / 25H2；26H2 需管理员权限）
- PowerShell 7
- Windows 11 26H2 上需要管理员权限，否则任务栏玻璃效果可能回退为原生效果。
## 状态
正式版本 0.1.2。

## 许可
基于 [liquid-glass-windows](https://github.com/Septuagint0201/liquid-glass-windows) 改造，MIT 协议，见 [LICENSE](LICENSE)。

## 安装
从 [Releases](https://github.com/lider-a-s/GlassGlow/releases) 下载 `GlassGlow-v0.1.2.zip`，解压后运行 `GlassGlow.exe`。需先装 PowerShell 7。

## 从源码构建
见 [docs/building.md](docs/building.md)。
