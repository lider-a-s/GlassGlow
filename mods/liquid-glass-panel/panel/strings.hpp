// 托盘面板的文字：简体中文版，结构与英文原版完全相同。
#pragma once
#include <string>
#include <utility>

namespace lg_text {
inline constexpr wchar_t app[]=L"玻光 GlassGlow";
inline constexpr wchar_t tip_on[]=L"玻光 GlassGlow：已开启";
inline constexpr wchar_t tip_starting[]=L"玻光 GlassGlow：正在启动";
inline constexpr wchar_t tip_paused[]=L"玻光 GlassGlow：已暂停";
inline constexpr wchar_t tip_off[]=L"玻光 GlassGlow：已关闭";
inline constexpr wchar_t tip_not_set_up[]=L"玻光 GlassGlow：尚未设置";
inline constexpr wchar_t tip_attention[]=L"玻光 GlassGlow：";
inline constexpr wchar_t gave_up[]=L"玻璃效果重试后已放弃";
inline constexpr wchar_t keeper_failed[]=L"守护进程因错误停止（见日志文件夹）";
inline constexpr wchar_t not_running[]=L"玻璃效果未运行";
inline constexpr wchar_t sign_in_wait[]=L"任务栏稳定后玻璃效果会自动开启";
inline constexpr wchar_t refused[]=L" 被拒绝";
inline constexpr wchar_t faulted[]=L" 因故障停止";
inline constexpr wchar_t shell_gave_up[]=L" 玻璃效果已放弃";
inline constexpr wchar_t dwm_blind[]=L"DWM 玻璃未检测到亚克力绘制";
inline constexpr wchar_t dwm_next_sign_in[]=L"DWM 玻璃将在下次登录时恢复";
inline constexpr wchar_t dwm_unpinned[]=L"DWM 玻璃保持关闭：Windows 的 DWM 文件比此版本更新";
inline constexpr wchar_t menu_open[]=L"打开玻光 GlassGlow";
inline constexpr wchar_t menu_pause[]=L"暂停";
inline constexpr wchar_t menu_resume[]=L"恢复";
inline constexpr wchar_t menu_profiles[]=L"配置文件";
inline constexpr wchar_t menu_profiles_none[]=L"（尚未读取）";
inline constexpr wchar_t menu_backdrop[]=L"背景";
inline constexpr wchar_t menu_backdrop_auto[]=L"自动";
inline constexpr wchar_t menu_backdrop_live[]=L"实时";
inline constexpr wchar_t menu_backdrop_still[]=L"静态";
inline constexpr wchar_t menu_sign_in[]=L"登录时启动";
inline constexpr wchar_t menu_logs[]=L"打开日志文件夹";
inline constexpr wchar_t menu_quit[]=L"退出";
inline constexpr wchar_t modified[]=L"（已更改）";
inline constexpr wchar_t failed_title[]=L"玻光 GlassGlow：操作失败";
inline constexpr wchar_t busy[]=L"玻光 GlassGlow 还在处理上一个更改";
inline constexpr wchar_t working[]=L"处理中…";
inline constexpr wchar_t last_failed[]=L"上一个更改失败：";
inline constexpr wchar_t pwsh_missing[]=L"未找到 PowerShell 7 (pwsh)";
inline constexpr wchar_t report_copied[]=L"状态报告已复制到剪贴板";
inline constexpr wchar_t const* surface_names[]{L"Win+X 菜单",L"音量和亮度显示",L"贴靠布局",L"贴靠辅助",
    L"任务栏提示",L"文件资源管理器菜单",L"文件资源管理器提示",L"文件资源管理器窗口"};
inline constexpr std::pair<wchar_t const*,wchar_t const*> host_names[]{{L"start",L"开始菜单"},{L"search",L"搜索"},
    {L"notifications",L"通知中心"},{L"quicksettings",L"快捷设置"},{L"banners",L"通知横幅"},{L"jumplists",L"跳转列表"}};
inline constexpr wchar_t state_on[]=L"开启";
inline constexpr wchar_t state_starting[]=L"正在启动";
inline constexpr wchar_t state_paused[]=L"已暂停";
inline constexpr wchar_t state_off[]=L"关闭";
inline constexpr wchar_t state_attention[]=L"需要处理";
inline constexpr wchar_t state_not_set_up[]=L"尚未设置";
inline constexpr wchar_t card_glass[]=L"玻璃效果";
inline constexpr wchar_t card_session[]=L"会话";
inline constexpr wchar_t card_surfaces[]=L"界面区域";
inline constexpr wchar_t card_shell[]=L"外壳玻璃";
inline constexpr wchar_t card_dwm[]=L"DWM 玻璃";
inline constexpr wchar_t card_sign_in[]=L"登录时启动";
inline constexpr wchar_t mark_refused[]=L"被拒绝（其 Windows 文件未知）";
inline constexpr wchar_t mark_faulted[]=L"因故障停止，直到玻璃效果再次启动";
inline constexpr wchar_t mark_fake[]=L"DWM 仿玻璃";
inline constexpr std::pair<wchar_t const*,wchar_t const*> xaml_words[]{
    {L"app",L"玻光 GlassGlow"},
    {L"nav_status",L"首页"},{L"nav_surfaces",L"界面与配置"},
    {L"brand_sub",L"液态玻璃 · 任务栏与外壳"},
    {L"status_title",L"首页"},{L"pause",L"暂停"},{L"retry",L"重试"},
    {L"master_switch",L"总开关"},{L"on_short",L"开启"},{L"off_short",L"关闭"},
    {L"components_title",L"玻璃组件"},
    {L"comp_taskbar",L"任务栏玻璃"},{L"comp_notifications",L"通知中心"},{L"comp_start",L"开始菜单"},
    {L"comp_note",L"组件运行状态由守护进程统一管理；总开关控制全部玻璃效果的启动与暂停。"},
    {L"runtime_title",L"运行状态"},
    {L"logs",L"打开日志文件夹"},{L"dumps",L"打开转储文件夹"},{L"report",L"复制状态报告"},
    {L"surfaces_title",L"界面区域和配置文件"},{L"surfaces",L"界面区域"},
    {L"surfaces_hint",L"Windows 的哪些部分使用玻璃效果。更改立即生效，并保留到下次启动。"},
    {L"explorer_mode",L"文件资源管理器窗口的玻璃效果"},{L"mode_glass",L"玻璃"},{L"mode_fake",L"DWM 仿玻璃"},
    {L"profiles",L"配置文件"},{L"profile",L"配置文件"},{L"use",L"使用"},{L"delete",L"删除"},
    {L"profile_name",L"名称：字母、数字、- 和 _"},{L"save_as",L"将外观另存为"},{L"rename_to",L"重命名为"},
    {L"behaviour",L"行为"},{L"backdrop",L"背景"},{L"auto",L"自动"},{L"live",L"实时"},{L"still",L"静态"},
    {L"recording",L"自动模式下，其他应用录屏时保持静态背景"},
    {L"theme",L"主题"},{L"theme_system",L"跟随 Windows"},{L"theme_dark",L"深色"},{L"theme_light",L"浅色"},
    {L"quality",L"质量"},{L"visual_first",L"视觉优先"},{L"power_saver",L"省电"},{L"custom",L"自定义"},
    {L"battery",L"使用电池时省电"},
    {L"nav_look",L"外观"},{L"look_title",L"外观"},
    {L"look_hint",L"更改立即应用于任务栏和外壳玻璃，并保留到下次启动。"},
    {L"look_quick",L"常用调节"},{L"look_quick_hint",L"文字清晰度、模糊和圆角集中在这里，其余参数在下方详细分组中。"},
    {L"preset_clear",L"清透"},{L"preset_balanced",L"均衡"},{L"preset_sharp",L"清晰"},
    {L"preset_note",L"预设只写入现有外观参数（模糊、色调、圆角和文字清晰度），应用后仍可继续微调。"},
    {L"preset_applied",L"已应用预设："},
    {L"corners_round",L"圆角"},{L"corners_classic",L"经典圆角"},
    {L"corners_hint",L"圆角：胶囊形任务栏，悬停时有水滴效果。经典：Windows 的 8 DIP 圆角，悬停滑动。"},
    {L"look_revert",L"还原"},{L"look_defaults",L"默认值"},
    {L"look_buttons_hint",L"还原会回到打开此页时的外观。默认值会设置默认外观；背景、质量和电池设置保持不变。"},
    {L"save_look",L"另存为配置文件"},
    {L"nav_dwm",L"高级"},{L"advanced_title",L"高级"},
    {L"advanced_perf",L"性能与兼容性"},{L"fps_label",L"帧率"},
    {L"advanced_autohide",L"任务栏自动隐藏支持"},
    {L"advanced_hint",L"这里的选项会影响帧率、自动隐藏或系统级行为；不影响日常使用的设置可以保持默认。"},
    {L"dwm_title",L"DWM 玻璃（默认关闭）"},
    {L"dwm_risk",L"风险说明：DWM 仿玻璃默认关闭。开启后会通过最高权限任务向 dwm.exe 加载适配器，需要管理员权限，可能影响系统稳定性或与其他 DWM 工具冲突；不了解风险时请保持关闭。"},
    {L"dwm_intro",L"DWM 仿玻璃：文件资源管理器窗口、经典标题栏和你选择的应用将获得 DWM 绘制的玻璃效果。每次登录时附加。"},
    {L"dwm_state",L"状态"},{L"dwm_refresh",L"重新读取状态"},
    {L"dwm_missing_title",L"未安装"},
    {L"dwm_missing",L"设置时未选择 DWM 部分。如需添加，请重新设置并包含它：使用 -AllowDwmFakeGlass 和 -DwmDirectory 运行 startup.ps1 -Action install（见 INSTALL.md）。"},
    {L"dwm_switches",L"开关"},
    {L"dwm_switch",L"DWM 仿玻璃"},{L"dwm_switch_hint",L"关闭会立即将其从 DWM 中移除，需要管理员权限。开启后，如果 DWM 自启动以来未绘制亚克力则立即生效，否则在下次登录时生效。"},
    {L"title_bars",L"标题栏"},{L"title_bars_hint",L"经典标题栏使用仿玻璃。关闭会立即停止辅助进程，需要管理员权限。"},
    {L"dwm_look",L"外观"},
    {L"dwm_blur",L"模糊"},{L"dwm_blur_hint",L"标题行后方的模糊，1 到 29（DWM 自身为 30）。"},
    {L"dwm_frost",L"磨砂"},{L"dwm_frost_hint",L"标题行下方的额外模糊，1 到 16，或关闭。"},
    {L"dwm_apply",L"应用"},{L"dwm_look_default",L"默认值（模糊 4，磨砂 15）"},
    {L"dwm_look_hint",L"一起应用，只需一次管理员确认。如果拒绝确认，外观仍会保存，并从下次登录起使用。"},
    {L"dwm_rules",L"规则"},
    {L"dwm_rules_hint",L"将窗口排除在仿玻璃之外，或让某个应用的整个背景使用仿玻璃。排除优先。辅助进程在一秒内读取规则。"},
    {L"rule_kind",L"规则的作用"},{L"rule_except",L"排除"},{L"rule_take",L"整个背景使用"},
    {L"rule_by",L"哪些窗口"},{L"rule_exe",L"程序 (exe=)"},{L"rule_class",L"窗口类 (class=)"},{L"rule_package",L"应用包 (package=)"},
    {L"rule_value",L"例如 notepad.exe"},{L"rule_add",L"添加规则"},
    {L"dwm_crash",L"DWM 崩溃后"},
    {L"dwm_crash_hint",L"如果仿玻璃运行时 DWM 重启，在允许之前不会再次附加。这需要管理员权限。"},
    {L"dwm_clear_crash",L"再次允许"},
    {L"nav_setup",L"设置"},{L"setup_title",L"设置玻光 GlassGlow"},
    {L"setup_intro",L"玻光 GlassGlow 在 Windows 11 自身的外壳上绘制玻璃效果。为此它会在 Windows 进程内运行代码。请先阅读 DISCLOSURE.md：其中列出了每一处位置、写入的每个文件和每项检查。仅在你拥有或管理的电脑上运行。"},
    {L"read_disclosure",L"阅读 DISCLOSURE.md"},
    {L"setup_taskbar",L"任务栏玻璃（必需）"},
    {L"setup_taskbar_hint",L"任务栏玻璃需要全部三项同意才能启动。"},
    {L"consent_diag",L"通过 Windows 的 XAML 诊断接口 (InitializeXamlDiagnosticsEx) 将任务栏玻璃加载到资源管理器中，如开发工具那样。它会占用该接口：使用该接口的其他工具不能同时运行。"},
    {L"consent_capture",L"使用 Windows 屏幕捕获来捕获玻璃后方的屏幕，并将任务栏窗口排除在捕获之外。实时背景开启时，这也会让它们不出现在其他捕获工具和截图中。画面保留在 GPU 上，不会写入任何地方。"},
    {L"consent_background",L"运行时隐藏玻璃下方任务栏自身的背景。会话结束时，它在资源管理器中的所有更改都会恢复。"},
    {L"setup_shell",L"外壳玻璃（可选）"},
    {L"consent_shell",L"开始菜单和搜索：通过相同的 XAML 诊断接口连接它们，将其窗口排除在捕获之外，并隐藏玻璃下方它们自身的亚克力。其构建文件夹将设为其应用容器身份可读。"},
    {L"consent_flyouts",L"还包括通知中心和快捷设置"},
    {L"consent_banners",L"还包括通知横幅"},
    {L"consent_jumplists",L"还包括任务栏跳转列表"},
    {L"setup_dwm",L"DWM 仿玻璃（可选）"},
    {L"consent_dwm",L"文件资源管理器窗口和经典标题栏：每次登录时由最高权限计划任务将适配器加载到 dwm.exe 中。安装时需要一次管理员权限。DWMBlurGlass 等 DWM 工具不能与它同时运行。"},
    {L"setup_fps",L"最高帧率（帧/秒）"},
    {L"setup_go",L"设置并启动"},
    {L"setup_pwsh_download",L"下载 PowerShell 7"},
    {L"nav_about",L"关于"},{L"about_title",L"关于"},
    {L"about_license_title",L"开源许可"},
    {L"about_license",L"基于 liquid-glass-windows 项目，遵循 MIT License（麻省理工学院许可证）。"},
    {L"about_copyright",L"Copyright (c) liquid-glass-windows contributors"},
    {L"about_github",L"GitHub 项目链接（占位）"},
    {L"about_privacy",L"运行时无遥测、无更新检查、无网络访问。你的设置位于 %LOCALAPPDATA%\\LiquidGlass。"},
    {L"open_folder",L"打开其文件夹"},
    {L"remove_title",L"移除玻光 GlassGlow"},
    {L"remove_hint",L"移除登录启动、开始菜单入口和 DWM 部分（需要管理员权限），然后停止玻璃效果。你的设置会保留在 %LOCALAPPDATA%\\LiquidGlass，直到你删除它。"},
    {L"remove_button",L"移除玻光 GlassGlow…"},
    {L"remove_confirm",L"现在移除玻光 GlassGlow 吗？玻璃效果将停止，下次登录时不会启动。"},
    {L"remove_yes",L"移除"},{L"cancel",L"取消"}};
inline constexpr wchar_t profile_name_bad[]=L"名称为 1 到 32 个字母、数字、- 和 _。";
inline constexpr wchar_t profile_builtin[]=L"内置配置文件不能更改或删除。";
inline constexpr std::pair<wchar_t const*,wchar_t const*> look_words[]{
    {L"group.material",L"材质"},{L"group.edge",L"边缘"},{L"group.shape",L"形状"},{L"group.light",L"光线"},
    {L"group.nested",L"悬停和嵌套玻璃"},{L"group.task_view",L"任务视图"},
    {L"group.explorer",L"使用 DWM 仿玻璃的文件资源管理器窗口"},{L"group.taskbar",L"任务栏自动隐藏"},
    {L"group.shell",L"外壳玻璃"},
    {L"group.advanced",L"高级"},
    {L"ior",L"折射率"},{L"ior.hint",L"玻璃弯折后方景物的强度。"},
    {L"thickness",L"厚度"},{L"thickness.hint",L"单位 DIP。玻璃越厚，背景弯折越远。"},
    {L"roughness",L"模糊"},{L"roughness.hint",L"背景模糊程度（粗糙度）：值越大越柔和。"},
    {L"dispersion",L"色散"},{L"dispersion.hint",L"玻璃弯折处的彩色边缘。"},
    {L"tint",L"色调"},{L"tint.hint",L"玻璃与色调混合的程度。深色模式至少使用 0.35。"},
    {L"tint_mode",L"色调颜色"},{L"tint_mode.hint",L"反转：浅色模式下使用深色调。"},
    {L"tint_mode.0",L"跟随主题"},{L"tint_mode.1",L"反转"},
    {L"light_tint",L"浅色调"},{L"light_tint.hint",L"浅色玻璃混合趋向的灰色，从 0（黑）到 255（白）。"},
    {L"reflection",L"反射"},{L"reflection.hint",L"边缘光线的强度。"},
    {L"refraction",L"折射"},{L"refraction.hint",L"关闭：玻璃只模糊和着色，不弯折。"},
    {L"profile",L"边缘轮廓"},{L"profile.hint",L"玻璃边缘截面的形状。"},
    {L"profile.0",L"斜面"},{L"profile.1",L"圆润"},{L"profile.2",L"柔和"},{L"profile.3",L"双曲线"},
    {L"shoulder",L"肩部"},{L"shoulder.hint",L"边缘弯曲带的宽度，单位 DIP。"},
    {L"edge",L"边缘高度"},{L"edge.hint",L"玻璃最边缘的高度，占厚度的比例。"},
    {L"bias",L"偏置"},{L"bias.hint",L"双曲线的偏置：越低，边缘曲线越陡。"},
    {L"exponent",L"指数"},{L"exponent.hint",L"曲线的幂次。"},
    {L"front",L"正面"},{L"front.hint",L"厚度在正面的比例；1 表示背面平坦。"},
    {L"scene_distance",L"场景距离"},{L"scene_distance.hint",L"背景在玻璃后方的距离；越远弯折越明显。"},
    {L"radius",L"圆角"},{L"radius.hint",L"圆角半径，单位 DIP。低于 24 时玻璃采用经典外观。"},
    {L"hover_drop",L"悬停"},{L"hover_drop.hint",L"指针所在项目下方的玻璃。"},
    {L"hover_drop.0",L"原生"},{L"hover_drop.1",L"水滴"},{L"hover_drop.2",L"滑动"},
    {L"island_merge",L"岛屿融合"},{L"island_merge.hint",L"任务栏岛屿融合的平滑程度，单位 DIP；0 保持硬边缘。"},
    {L"pill_merge",L"胶囊融合"},{L"pill_merge.hint",L"任务栏项目下方胶囊之间的同样设置。"},
    {L"island_padding",L"岛屿内边距"},{L"island_padding.hint",L"岛屿两端的空间，单位 DIP。"},
    {L"light_x",L"光线，横向"},{L"light_x.hint",L"光线的位置，距显示器左边缘的 DIP 数。"},
    {L"light_y",L"光线，纵向"},{L"light_y.hint",L"光线的位置，距显示器上边缘的 DIP 数。"},
    {L"compact_roughness",L"嵌套粗糙度"},{L"compact_roughness.hint",L"玻璃叠玻璃时，如任务栏项目下方的胶囊，占粗糙度的比例。"},
    {L"compact_tint",L"嵌套色调"},{L"compact_tint.hint",L"占色调的比例。"},
    {L"compact_depth",L"嵌套深度"},{L"compact_depth.hint",L"占场景距离的比例。"},
    {L"backdrop_blur",L"模糊壁纸"},{L"backdrop_blur.hint",L"任务视图的玻璃会模糊它弯折的壁纸。"},
    {L"follow",L"跟随窗口"},{L"follow.hint",L"玻璃随窗口移动。视觉优先和省电模式保持开启；自定义模式可设置。"},
    {L"fake_tint",L"着色部分"},{L"fake_tint.hint",L"文件资源管理器窗口的哪些部分使用仿玻璃色调。"},
    {L"fake_tint.0",L"都不"},{L"fake_tint.1",L"标题行"},{L"fake_tint.2",L"磨砂部分"},{L"fake_tint.3",L"两者"},
    {L"auto_hide",L"自动隐藏支持"},{L"auto_hide.hint",L"Windows 任务栏自动隐藏时，滑出后继续显示液态玻璃和悬停水滴，隐藏时交还系统任务栏。关闭后，自动隐藏模式下保持系统原生任务栏；不开启自动隐藏时不受影响。"},
    {L"text_clarity",L"文字清晰度"},{L"text_clarity.hint",L"通知中心、开始菜单等外壳玻璃的深色底强度（0=35%，1=45%）；越深，亮背景上的白字越清楚。"},
    {L"edge_mirror",L"边缘镜像"},{L"edge_mirror.hint",L"超出捕获区域时背景镜像显示，而非拉伸。"}};
inline std::wstring look_word(std::wstring const& key) {
    for(auto const& [k,v]:look_words) if(key==k) return v;
    return key;
}
inline constexpr wchar_t look_default[]=L"默认值：";
inline constexpr wchar_t look_reset[]=L"恢复默认值：";
inline constexpr wchar_t look_value[]=L" 值";
inline constexpr wchar_t look_profile_in_use[]=L"使用中的配置文件：";
inline constexpr wchar_t look_no_profile[]=L"未使用配置文件";
inline constexpr wchar_t look_saved[]=L"将外观另存为 ";
inline constexpr wchar_t dwm_declined[]=L"管理员确认被拒绝：更改已保存，将从下次登录起使用。";
inline constexpr wchar_t dwm_last[]=L"上一个更改：";
inline constexpr wchar_t rule_bad[]=L"规则的值是一个词：字母、数字和 . _ - + # @ ! ~ { } ( ) [ ] :";
inline constexpr wchar_t rule_remove[]=L"移除规则 ";
inline constexpr wchar_t dwm_s_switch[]=L"开关：";
inline constexpr wchar_t setup_windows[]=L"Windows：版本 ";
inline constexpr wchar_t setup_windows_ok[]=L"，受支持。";
inline constexpr wchar_t setup_windows_bad[]=L"：玻璃效果仅在版本 22631、26100、26200 和 26300（23H2 到 26H2）上运行。";
inline constexpr wchar_t setup_pwsh_ok[]=L"PowerShell 7：";
inline constexpr wchar_t setup_pwsh_missing[]=L"未找到 PowerShell 7 (pwsh)：请先安装。";
inline constexpr wchar_t setup_pwsh_download[]=L"下载 PowerShell 7";
inline constexpr wchar_t setup_pwsh_download_url[]=L"https://learn.microsoft.com/zh-cn/powershell/scripting/install/installing-powershell-on-windows";
inline constexpr wchar_t setup_package[]=L"此版本：";
inline constexpr wchar_t setup_no_package[]=L"此处没有发布文件夹：请从解压的发布包设置（其 manifest.json 列出构建），或按 INSTALL.md 使用 startup.ps1。";
inline constexpr wchar_t setup_working[]=L"正在设置：解除文件夹阻止、让外壳玻璃可读、安装、然后启动。这需要一两分钟。";
inline constexpr wchar_t setup_not_in_release[]=L"（不在此版本中）";
inline constexpr wchar_t comp_running[]=L"运行中";
inline constexpr wchar_t comp_native[]=L"原生回退";
inline constexpr wchar_t comp_stopping[]=L"已停止";
inline constexpr wchar_t comp_stopped[]=L"已暂停";
inline constexpr wchar_t preset_applied[]=L"已应用预设：";
inline constexpr wchar_t comp_not_started[]=L"未启动";
inline constexpr wchar_t about_version[]=L"玻光 GlassGlow ";
inline constexpr wchar_t about_development[]=L"开发构建";
inline constexpr wchar_t about_taskbar[]=L"任务栏玻璃：";
inline constexpr wchar_t about_shell[]=L"外壳玻璃：";
inline constexpr wchar_t about_dwm[]=L"DWM 部分：";
inline constexpr wchar_t about_panel[]=L"此面板：";
inline constexpr wchar_t about_none[]=L"未包含";
inline constexpr wchar_t about_not_set_up[]=L"尚未设置。";
inline constexpr wchar_t removing[]=L"正在移除：登录启动和 DWM 部分，然后停止玻璃效果。停止可能需要几分钟。";
inline constexpr wchar_t remove_not_done[]=L"什么都没有移除，玻璃效果继续运行：移除 DWM 部分需要管理员权限，而该步骤未完成（拒绝确认会这样）。";
inline constexpr wchar_t removed_title[]=L"玻光 GlassGlow 已移除";
inline constexpr wchar_t removed_text[]=L"玻光 GlassGlow 已移除：登录启动、开始菜单入口和 DWM 部分已删除，玻璃效果已停止。\n\n删除其文件夹前请先注销并重新登录：资源管理器和外壳宿主在重启前仍占用玻璃效果的文件。\n\n你的设置会保留在 %LOCALAPPDATA%\\LiquidGlass，直到你删除它。";
inline constexpr wchar_t dwm_s_in[]=L"；当前在 DWM 中：";
inline constexpr wchar_t dwm_s_blind[]=L"（未检测到亚克力绘制：盲）";
inline constexpr wchar_t dwm_s_unpinned[]=L"\n未固定：";
inline constexpr wchar_t dwm_s_unpinned_end[]=L"。此版本没有这些 DWM 文件的固定信息（由 Windows 更新带来），因此 DWM 部分保持在 DWM 之外。带有其固定信息的新版本会将其恢复。";
inline constexpr wchar_t dwm_s_titles[]=L"标题栏：";
inline constexpr wchar_t dwm_s_helper[]=L"；辅助进程：";
inline constexpr wchar_t dwm_s_running[]=L"运行中";
inline constexpr wchar_t dwm_s_not_running[]=L"未运行";
inline constexpr wchar_t dwm_s_look[]=L"外观：模糊 ";
inline constexpr wchar_t dwm_s_frost[]=L"，磨砂 ";
inline constexpr wchar_t dwm_s_defaults[]=L"（默认值）";
inline constexpr wchar_t dwm_s_rules[]=L"规则：";
inline constexpr wchar_t on_cap[]=L"开启";
inline constexpr wchar_t off_cap[]=L"关闭";
inline constexpr wchar_t st_report[]=L" 状态\n";
inline constexpr wchar_t st_keeper[]=L"守护进程：";
inline constexpr wchar_t st_running[]=L"运行中";
inline constexpr wchar_t st_not_running[]=L"未运行";
inline constexpr wchar_t st_phase[]=L"，阶段 ";
inline constexpr wchar_t st_none[]=L"无";
inline constexpr wchar_t st_sessions[]=L" 个会话，";
inline constexpr wchar_t st_early[]=L" 连续提前结束";
inline constexpr wchar_t st_last[]=L"上次：";
inline constexpr wchar_t st_since[]=L"自：";
inline constexpr wchar_t st_build[]=L"构建：";
inline constexpr wchar_t st_drawing[]=L"绘制：";
inline constexpr wchar_t st_frames[]=L" 帧；";
inline constexpr wchar_t st_fps_most[]=L" 帧/秒最高（";
inline constexpr wchar_t st_on_battery[]=L"，使用电池";
inline constexpr wchar_t st_backdrop[]=L"背景：";
inline constexpr wchar_t st_still[]=L"静态";
inline constexpr wchar_t st_live[]=L"实时";
inline constexpr wchar_t st_asked[]=L"（请求：";
inline constexpr wchar_t st_why_virtual[]=L" 虚拟显示器；";
inline constexpr wchar_t st_why_remote[]=L" 远程会话；";
inline constexpr wchar_t st_why_recording[]=L" 屏幕录制；";
inline constexpr wchar_t st_why_fullscreen[]=L" 全屏应用；";
inline constexpr wchar_t st_still_because[]=L"静态原因：";
inline constexpr wchar_t st_no_session[]=L"没有会话在运行。";
inline constexpr wchar_t st_not_started[]=L"未启动。";
inline constexpr wchar_t st_not_installed[]=L"未安装。";
inline constexpr wchar_t st_dwm_switch[]=L"开关：";
inline constexpr wchar_t st_dwm_titles[]=L"；标题栏：";
inline constexpr wchar_t st_dwm_in[]=L"在 DWM 中：";
inline constexpr wchar_t st_dwm_blind[]=L"；盲（未检测到亚克力绘制）";
inline constexpr wchar_t st_dwm_unpinned[]=L"；此版本无固定信息：";
inline constexpr wchar_t st_consent_saved[]=L"；同意已保存，";
inline constexpr wchar_t st_fps[]=L" 帧/秒";
inline constexpr wchar_t st_not_set_up[]=L"；尚未设置";
inline constexpr wchar_t fps_note_set_up[]=L"设置为 ";
inline constexpr wchar_t fps_note_caps[]=L" 帧/秒；视觉优先上限为显示器刷新率，省电上限为 60。";
inline constexpr wchar_t on_word[]=L"开启";
inline constexpr wchar_t off_word[]=L"关闭";
inline constexpr wchar_t yes_word[]=L"是";
inline constexpr wchar_t no_word[]=L"否";
}
