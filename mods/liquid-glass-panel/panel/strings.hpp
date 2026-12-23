// 托盘面板的文字：简体中文版，结构与英文原版完全相同。
#pragma once
#include <string>
#include <utility>

namespace lg_text {
inline constexpr wchar_t app[]=L"玻光 GlassGlow";
inline constexpr wchar_t tip_on[]=L"玻光 GlassGlow 运行中";
inline constexpr wchar_t tip_starting[]=L"玻光 GlassGlow 正在启动";
inline constexpr wchar_t tip_paused[]=L"玻光 GlassGlow 已停止";
inline constexpr wchar_t tip_off[]=L"玻光 GlassGlow 已停止";
inline constexpr wchar_t tip_not_set_up[]=L"玻光 GlassGlow：尚未设置";
inline constexpr wchar_t tip_attention[]=L"玻光 GlassGlow：";
inline constexpr wchar_t gave_up[]=L"玻璃效果重试后已放弃";
inline constexpr wchar_t keeper_failed[]=L"守护进程因错误停止（见日志文件夹）";
inline constexpr wchar_t keeper_gone[]=L"守护进程已不在运行，玻璃效果已停止（打开总开关可恢复）";
inline constexpr wchar_t resume_declined[]=L"管理员授权被取消，玻璃没有启动；再点一次总开关可以重新授权";
inline constexpr wchar_t resume_no_session[]=L"已请求管理员启动，但还没看到玻璃会话；请查看日志文件夹里的 log.txt";
inline constexpr wchar_t not_running[]=L"玻璃效果未运行";
inline constexpr wchar_t sign_in_wait[]=L"任务栏稳定后玻璃效果会自动开启";
inline constexpr wchar_t refused[]=L" 被拒绝";
inline constexpr wchar_t faulted[]=L" 因故障停止";
inline constexpr wchar_t shell_gave_up[]=L" 玻璃效果已放弃";
inline constexpr wchar_t dwm_blind[]=L"窗口玻璃（高级）未检测到亚克力绘制";
inline constexpr wchar_t dwm_next_sign_in[]=L"窗口玻璃（高级）将在下次登录时恢复";
inline constexpr wchar_t dwm_unpinned[]=L"窗口玻璃（高级）保持关闭：系统文件比当前版本新";
inline constexpr wchar_t dwm_removed[]=L"窗口玻璃（高级）模块已移除，本次安装不包含它；任务栏、开始、通知和快捷设置的玻璃不受影响。";
inline constexpr wchar_t menu_open[]=L"打开面板";
inline constexpr wchar_t menu_pause[]=L"关闭玻璃";
inline constexpr wchar_t menu_resume[]=L"开启玻璃";
inline constexpr wchar_t menu_profiles[]=L"配置文件";
inline constexpr wchar_t menu_profiles_none[]=L"（尚未读取）";
inline constexpr wchar_t menu_backdrop[]=L"背景";
inline constexpr wchar_t menu_backdrop_auto[]=L"自动";
inline constexpr wchar_t menu_backdrop_live[]=L"实时";
inline constexpr wchar_t menu_backdrop_still[]=L"静态";
inline constexpr wchar_t menu_sign_in[]=L"登录时启动";
inline constexpr wchar_t menu_logs[]=L"打开日志文件夹";
inline constexpr wchar_t menu_quit[]=L"退出玻光";
inline constexpr wchar_t modified[]=L"（已更改）";
inline constexpr wchar_t failed_title[]=L"玻光 GlassGlow：操作失败";
inline constexpr wchar_t busy[]=L"玻光 GlassGlow 还在处理上一个更改";
inline constexpr wchar_t working[]=L"处理中…";
inline constexpr wchar_t last_failed[]=L"上一个更改失败：";
inline constexpr wchar_t pwsh_missing[]=L"未找到 PowerShell 7 (pwsh)";
// The start-up self-check (2026-12-22): found is not enough, it has to run.
inline constexpr wchar_t pwsh_check_title[]=L"PowerShell 7 无法运行";
inline constexpr wchar_t pwsh_check_body[]=L"玻光 GlassGlow 的玻璃效果由 PowerShell 7 脚本启动。检测到 PowerShell 7 已安装但无法运行，因此玻璃效果与设置都无法启动。请重新安装 PowerShell 7（官方安装包），再右键托盘图标点「恢复」。";
inline constexpr wchar_t pwsh_check_none[]=L"未找到 pwsh.exe";
inline constexpr wchar_t pwsh_check_cannot_start[]=L"无法启动 pwsh.exe（错误";
inline constexpr wchar_t pwsh_check_timeout[]=L"pwsh.exe 在 20 秒内没有结束";
inline constexpr wchar_t pwsh_check_exit[]=L"pwsh.exe 退出代码";
inline constexpr wchar_t pwsh_check_not7[]=L"pwsh.exe 不是 PowerShell 7";
inline constexpr wchar_t pwsh_check_download[]=L"下载 PowerShell 7";
inline constexpr wchar_t pwsh_check_later[]=L"稍后再说";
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
inline constexpr wchar_t card_dwm[]=L"窗口玻璃（高级）";
inline constexpr wchar_t card_sign_in[]=L"登录时启动";
inline constexpr wchar_t mark_refused[]=L"被拒绝（其 Windows 文件未知）";
inline constexpr wchar_t mark_faulted[]=L"因故障停止，直到玻璃效果再次启动";
inline constexpr wchar_t mark_fake[]=L"窗口玻璃（高级）";
inline constexpr std::pair<wchar_t const*,wchar_t const*> xaml_words[]{
    {L"app",L"玻光 GlassGlow"},
    {L"nav_status",L"首页"},{L"nav_surfaces",L"界面与配置"},
    {L"sidebar_startup",L"开机自启动"},{L"uninstall_link",L"卸载玻光 GlassGlow"},
    {L"brand_sub",L"液态玻璃 · 任务栏与外壳"},
    {L"status_title",L"首页"},{L"pause",L"暂停"},{L"retry",L"重试"},
    {L"master_switch",L"总开关"},{L"on_short",L"开启"},{L"off_short",L"关闭"},
    {L"components_title",L"玻璃组件"},
    {L"comp_taskbar",L"任务栏玻璃"},{L"comp_notifications",L"通知中心"},{L"comp_start",L"开始菜单"},
    {L"comp_note",L"组件运行状态由守护进程统一管理；总开关控制全部玻璃效果的启动与暂停。"},
    {L"runtime_title",L"运行状态"},
    {L"logs",L"打开日志文件夹"},{L"dumps",L"打开转储文件夹"},{L"report",L"复制状态报告"},
    {L"surfaces_title",L"界面与配置"},{L"surfaces",L"界面区域"},
    {L"surfaces_hint",L"Windows 的哪些部分使用玻璃效果。更改立即生效，并保留到下次启动。"},
    {L"explorer_mode",L"文件资源管理器窗口的玻璃效果"},{L"mode_glass",L"玻璃"},{L"mode_fake",L"窗口玻璃（高级）"},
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
    {L"shell_targets",L"外壳目标"},
    {L"shell_targets_hint",L"默认只开通知中心、开始菜单和快捷设置；下面三项默认关闭，可按需单独打开。切换后外壳玻璃会短暂重载。"},
    {L"shell_search",L"搜索"},
    {L"shell_search_hint",L"开始菜单和任务栏里的搜索面板玻璃。"},
    {L"shell_banners",L"通知横幅"},
    {L"shell_banners_hint",L"屏幕角落弹出的通知横幅玻璃。"},
    {L"shell_jumplists",L"任务栏跳转列表"},
    {L"shell_jumplists_hint",L"右键任务栏图标弹出的跳转列表玻璃。"},
    {L"corners_round",L"圆角"},{L"corners_classic",L"经典圆角"},
    {L"corners_hint",L"圆角：胶囊形任务栏，悬停时有水滴效果。经典：Windows 的 8 DIP 圆角，悬停滑动。"},
    {L"look_revert",L"还原"},{L"look_defaults",L"默认值"},
    {L"look_buttons_hint",L"还原会回到打开此页时的外观。默认值会设置默认外观；背景、质量和电池设置保持不变。"},
    {L"save_look",L"另存为配置文件"},
    {L"nav_dwm",L"高级"},{L"advanced_title",L"高级"},
    {L"advanced_perf",L"性能与兼容性"},{L"fps_label",L"帧率"},
    {L"advanced_autohide",L"任务栏自动隐藏支持"},
    {L"advanced_hint",L"这里的选项会影响帧率、自动隐藏或系统级行为；不影响日常使用的设置可以保持默认。"},
    {L"dwm_title",L"窗口玻璃（高级）"},
    {L"dwm_risk",L"窗口玻璃（高级）：默认关闭，普通使用不需要。开启需管理员权限，可能被杀毒软件拦截。"},
    {L"dwm_intro",L"窗口玻璃（高级）：开启后，文件资源管理器窗口、经典标题栏和指定应用会使用玻璃效果；每次登录时自动附加。"},
    {L"dwm_state",L"状态"},{L"dwm_refresh",L"重新读取状态"},
    {L"dwm_missing_title",L"未安装"},
    {L"dwm_missing",L"本次安装已移除窗口玻璃（高级）模块，普通使用不需要它；任务栏、开始、通知和快捷设置的玻璃不受影响。"},
    {L"dwm_switches",L"开关"},
    {L"dwm_switch",L"启用窗口玻璃（高级）"},{L"dwm_switch_hint",L"窗口玻璃（高级）：默认关闭，普通使用不需要。开启需管理员权限，可能被杀毒软件拦截。"},
    {L"title_bars",L"标题栏玻璃"},{L"title_bars_hint",L"让经典标题栏使用窗口玻璃；关闭会立即停止辅助进程，需要管理员权限。"},
    {L"dwm_look",L"外观"},
    {L"dwm_blur",L"背景模糊"},{L"dwm_blur_hint",L"标题行后方的模糊强度，范围 1 到 29（系统默认为 30）。"},
    {L"dwm_frost",L"额外磨砂"},{L"dwm_frost_hint",L"标题行下方的额外磨砂强度，范围 1 到 16，也可以关闭。"},
    {L"dwm_apply",L"应用"},{L"dwm_look_default",L"默认值（模糊 4，磨砂 15）"},
    {L"dwm_look_hint",L"一起应用；需要管理员权限。拒绝确认时，外观仍会保存并在下次登录生效。"},
    {L"dwm_rules",L"应用规则"},
    {L"dwm_rules_hint",L"将窗口排除在窗口玻璃之外，或让指定应用的整个背景使用窗口玻璃；排除规则优先。"},
    {L"rule_kind",L"规则方式"},{L"rule_except",L"排除窗口"},{L"rule_take",L"整个背景使用"},
    {L"rule_by",L"匹配方式"},{L"rule_exe",L"按程序"},{L"rule_class",L"按窗口类"},{L"rule_package",L"按应用包"},
    {L"rule_value",L"例如 notepad.exe"},{L"rule_add",L"添加规则"},
    {L"dwm_crash",L"窗口玻璃异常退出后"},
    {L"dwm_crash_hint",L"如果窗口玻璃运行期间系统桌面服务重启，需要再次允许后才会附加。这需要管理员权限。"},
    {L"dwm_clear_crash",L"再次允许"},
    {L"nav_setup",L"设置"},{L"setup_title",L"设置玻光 GlassGlow"},
    {L"setup_intro",L"玻光 GlassGlow 会在 Windows 11 的外壳上绘制玻璃效果，因此需要在系统进程内运行少量代码。请先阅读安全披露说明，其中列出了工作位置、写入的文件和各项检查。仅在你拥有或管理的电脑上使用。"},
    {L"read_disclosure",L"阅读安全披露说明"},
    {L"setup_taskbar",L"任务栏玻璃（必需）"},
    {L"setup_taskbar_hint",L"任务栏玻璃需要完成以下三项授权才能启动。"},
    {L"consent_diag",L"通过 Windows 的 XAML 诊断接口把任务栏玻璃加载到资源管理器中；该接口同一时间只能由一个工具占用。"},
    {L"consent_capture",L"使用 Windows 屏幕捕获读取玻璃后方的画面，并将任务栏窗口排除在捕获之外。开启实时背景时，其他截图或录屏工具也看不到该任务栏。画面只保留在显卡上，不会写入磁盘。"},
    {L"consent_background",L"运行时隐藏玻璃下方任务栏原本的背景；会话结束后，资源管理器中的相关改动会全部恢复。"},
    {L"setup_shell",L"外壳玻璃（可选）"},
    {L"consent_shell",L"开始菜单和搜索：连接它们的系统界面，把窗口排除在捕获之外，并隐藏玻璃下方原有的亚克力背景。搜索默认关闭，安装后可在面板里单独打开。"},
    {L"consent_flyouts",L"还包括通知中心和快捷设置"},
    {L"consent_banners",L"还包括通知横幅"},
    {L"consent_jumplists",L"还包括任务栏跳转列表"},
    {L"setup_dwm",L"窗口玻璃（高级，可选）"},
    {L"consent_dwm",L"窗口玻璃（高级）：默认关闭，普通使用不需要。开启需管理员权限，可能被杀毒软件拦截。"},
    {L"setup_fps",L"最高帧率（帧/秒）"},
    {L"setup_go",L"保存设置并启动"},
    {L"setup_pwsh_download",L"下载 PowerShell 7"},
    {L"nav_about",L"关于"},{L"about_title",L"关于玻光 GlassGlow"},
    {L"about_license_title",L"开源许可"},
    {L"about_license",L"LICENSE：MIT License"},
 {L"about_github",L"GitHub：https://github.com/lider-a-s/GlassGlow"},
    {L"about_check_update",L"检查更新"},{L"about_update_download",L"下载新版"},
    {L"about_intro",L"玻光 GlassGlow 是一款面向 Windows 11 的液态玻璃外壳工具，为任务栏、通知中心、开始菜单等系统界面带来统一的玻璃质感。"},
    {L"about_privacy",L"玻光 GlassGlow 不收集遥测、不自动检查更新；仅点击「检查更新」时访问 GitHub。所有设置只保存在本机的玻光设置文件夹中。"},
    {L"open_folder",L"打开程序文件夹"},
    {L"remove_title",L"移除玻光 GlassGlow"},
    {L"remove_hint",L"移除登录启动、开始菜单入口和窗口玻璃（高级）组件（需要管理员权限），然后停止玻璃效果。设置会保留在本机的玻光设置文件夹中，直到手动删除。"},
    {L"remove_button",L"移除玻光 GlassGlow…"},
    {L"remove_confirm",L"现在移除玻光 GlassGlow 吗？玻璃效果将停止，下次登录时不会启动。"},
    {L"remove_yes",L"移除"},{L"cancel",L"取消"},
    {L"uninstall_title",L"卸载玻光 GlassGlow"},
    {L"uninstall_hint",L"停止任务栏、外壳和面板进程，删除开机启动快捷方式、开始菜单入口和安装目录；设置与状态目录会在卸载时询问保留或删除。"},
    {L"uninstall_button",L"卸载"},
    {L"uninstall_confirm",L"确认卸载玻光 GlassGlow 吗？点击「确认卸载」将运行发行包根目录的 uninstall.ps1，停止玻璃效果并删除安装文件；设置目录可在脚本运行时选择是否保留。"},
    {L"uninstall_yes",L"确认卸载"}};
inline constexpr wchar_t profile_name_bad[]=L"名称为 1 到 32 个字母、数字、- 和 _。";
inline constexpr wchar_t profile_builtin[]=L"内置配置文件不能更改或删除。";
inline constexpr std::pair<wchar_t const*,wchar_t const*> look_words[]{
    {L"preset_clear",L"清透"},{L"preset_balanced",L"均衡"},{L"preset_sharp",L"清晰"},
    {L"group.material",L"材质"},{L"group.edge",L"边缘"},{L"group.shape",L"形状"},{L"group.light",L"光线"},
    {L"group.nested",L"悬停和嵌套玻璃"},{L"group.task_view",L"任务视图"},
    {L"group.explorer",L"使用窗口玻璃（高级）的文件资源管理器窗口"},{L"group.taskbar",L"任务栏自动隐藏"},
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
    {L"fake_tint",L"着色部分"},{L"fake_tint.hint",L"文件资源管理器窗口的哪些部分使用窗口玻璃色调。"},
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
inline constexpr wchar_t setup_pwsh_broken[]=L"PowerShell 7：找到但无法运行 · ";
inline constexpr wchar_t setup_pwsh_download[]=L"下载 PowerShell 7";
inline constexpr wchar_t setup_pwsh_download_url[]=L"https://learn.microsoft.com/zh-cn/powershell/scripting/install/installing-powershell-on-windows";
inline constexpr wchar_t setup_package[]=L"当前版本：";
inline constexpr wchar_t setup_no_package[]=L"此处没有可用的发布文件：请从解压后的发行包进行设置，或查看安装说明。";
inline constexpr wchar_t setup_working[]=L"正在设置：解除文件夹阻止、让外壳玻璃可读、安装、然后启动。这需要一两分钟。";
inline constexpr wchar_t setup_not_in_release[]=L"（不在此版本中）";
inline constexpr wchar_t comp_running[]=L"运行中";
inline constexpr wchar_t comp_native[]=L"原生回退";
inline constexpr wchar_t comp_stopping[]=L"已停止";
inline constexpr wchar_t comp_stopped[]=L"已暂停";
inline constexpr wchar_t preset_applied[]=L"已应用预设：";
inline constexpr wchar_t comp_not_started[]=L"未启动";
inline constexpr wchar_t app_version[]=L"0.1.2";
inline constexpr wchar_t update_api_url[]=L"https://api.github.com/repos/lider-a-s/GlassGlow/releases?per_page=1";
inline constexpr wchar_t update_page_url[]=L"https://github.com/lider-a-s/GlassGlow/releases/latest";
inline constexpr wchar_t update_checking[]=L"正在检查更新…";
inline constexpr wchar_t update_latest[]=L"已是最新版本（0.1.2）。";
inline constexpr wchar_t update_available[]=L"发现新版本：";
inline constexpr wchar_t update_available_hint[]=L" 可点击「下载新版」打开下载页。";
inline constexpr wchar_t update_failed[]=L"检查失败，请重试。";
inline constexpr wchar_t about_version[]=L"玻光 GlassGlow ";
inline constexpr wchar_t about_development[]=L"开发构建";
inline constexpr wchar_t about_taskbar[]=L"任务栏玻璃：";
inline constexpr wchar_t about_shell[]=L"外壳玻璃：";
inline constexpr wchar_t about_dwm[]=L"窗口玻璃模块：未包含";
inline constexpr wchar_t about_panel[]=L"面板程序：";
inline constexpr wchar_t about_none[]=L"未包含";
inline constexpr wchar_t about_not_set_up[]=L"尚未设置。";
inline constexpr wchar_t removing[]=L"正在移除：登录启动、开始菜单入口和窗口玻璃（高级）组件，然后停止玻璃效果。停止可能需要几分钟。";
inline constexpr wchar_t uninstalling[]=L"正在打开卸载脚本…";
inline constexpr wchar_t remove_not_done[]=L"没有移除任何内容，玻璃效果继续运行：移除窗口玻璃（高级）组件需要管理员权限，而该步骤未完成（拒绝确认会这样）。";
inline constexpr wchar_t removed_title[]=L"玻光 GlassGlow 已移除";
inline constexpr wchar_t removed_text[]=L"玻光 GlassGlow 已移除：登录启动、开始菜单入口和窗口玻璃（高级）组件已删除，玻璃效果已停止。\n\n删除文件夹前请先注销并重新登录：资源管理器和外壳宿主在重启前仍占用玻璃效果的文件。\n\n设置会保留在本机的玻光设置文件夹中，直到手动删除。";
inline constexpr wchar_t dwm_s_in[]=L"；当前已启用：";
inline constexpr wchar_t dwm_s_blind[]=L"（未检测到亚克力绘制）";
inline constexpr wchar_t dwm_s_unpinned[]=L"\n未匹配的系统文件：";
inline constexpr wchar_t dwm_s_unpinned_end[]=L"。当前版本没有这些系统文件的匹配信息（可能由 Windows 更新带来），因此窗口玻璃（高级）保持关闭。带有匹配信息的新版本会将其恢复。";
inline constexpr wchar_t dwm_s_titles[]=L"标题栏玻璃：";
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
inline constexpr wchar_t st_dwm_titles[]=L"；标题栏玻璃：";
inline constexpr wchar_t st_dwm_in[]=L"已启用：";
inline constexpr wchar_t st_dwm_blind[]=L"；未检测到亚克力绘制";
inline constexpr wchar_t st_dwm_unpinned[]=L"；无匹配信息的系统文件：";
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
