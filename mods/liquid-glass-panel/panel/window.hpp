// The tray panel's window (0.2.1-preview.1, S4 to S7; included by panel.cpp after its state and actions). System XAML in a
// DesktopWindowXamlSource (S2), in a process of its own, `GlassGlow.exe --window`, started when the window is opened and
// ended when it is closed (P5). A first version ran the window on a thread of the tray's process. Each closing left
// about 2.6 MB and two threads behind (20 openings on the 24H2 VM: private 22 to 74 MB, 56 threads), because XAML does
// not let go of a thread it has run on. Now the tray never loads XAML, and a closed window gives everything back.
//   - The window's process reads the state itself (the same read_state, every second while open, and the watcher).
//   - It changes nothing itself: each control sends a command string to the tray (WM_COPYDATA, the path of
//     `GlassGlow.exe --do`), which runs it in its one queue and sends back how many are pending and the last failure.
//     With no tray running, the window's process runs the command itself.
//   - The Look page (S5): a row per style key of lg_look::keys, each with its own reset. Changes are sent as one
//     `look KEY=VALUE ...` command at most every 100 ms, so a slider being dragged sends at most 10 a second, and its
//     last value always goes.
//   - The DWM page (S6): the fake glass's switches, look, rules and state, each change through style.ps1 dwm in the
//     tray's queue. The window passes its foreground right on with each command, so an administrator prompt that a
//     command raises comes up in front.
//   - The Set up page (S7, D5), first in the list while nothing is set up: each consent in DISCLOSURE.md's words, then
//     one command, setup, for the tray to install from the release folder. The About page: the version and builds,
//     and uninstall GlassGlow behind a confirmation.
//   - The page's look: XAML's own Acrylic of the host backdrop as the background (DWM's Mica does not show through an
//     island, S2), a small style set of our own (rounded controls), the theme of Windows (or --window-theme).
#pragma once
#include <dwmapi.h>
#include <psapi.h>
#include <shobjidl.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>

namespace lg_window {
namespace wux=winrt::Windows::UI::Xaml;
namespace wuxc=winrt::Windows::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;

static std::atomic<HWND> g_hwnd{};
static std::wstring g_theme_option=L"system"; // --window-theme system|dark|light (tests)
static constexpr UINT msg_view=WM_APP+20;
static constexpr UINT msg_update=WM_APP+21;
struct UpdateCheckResult {
    enum class Status { failed, latest, available };
    Status status{Status::failed}; std::wstring latest, url, detail;
};
static std::atomic<bool> g_update_busy{};
static std::wstring g_update_url;
static ULONGLONG g_opened_at{};
static ULONGLONG g_hold_until{}; // after a change sent from here, the controls keep what was set until the state has it
// The Look page (S5): the changes not sent yet, when the last went, and the look when the page first opened (Revert).
static constexpr UINT_PTR timer_look=7;
static std::map<std::wstring,std::wstring> g_look_dirty; static ULONGLONG g_look_sent{}, g_look_hold_until{}; static bool g_look_timer{};
static lg_style::GlassStyle g_look_opened; static bool g_look_snapshot{};
// The DWM page (S6): opened once (its details read then and after each change); its look moved here and not applied.
static bool g_dwm_seen{}, g_dwm_look_edited{};
static void look_flush();

static std::wstring memory_text() {
    PROCESS_MEMORY_COUNTERS_EX pmc{}; pmc.cb=sizeof(pmc);
    GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),sizeof(pmc));
    wchar_t text[96]{}; swprintf_s(text,L"private %.1f MB, working set %.1f MB",double(pmc.PrivateUsage)/1048576.0,double(pmc.WorkingSetSize)/1048576.0);
    return text;
}
static void send(std::wstring const& command) {
    if(command.rfind(L"look",0)!=0) look_flush(); // the Look page's last changes go first, in order
    g_hold_until=GetTickCount64()+1500;
    if(const HWND tray=FindWindowW(L"LiquidGlassPanel",nullptr)) {
        // This window has the foreground: the tray may take it, and passes it to the command it runs (S6).
        DWORD tray_pid{}; GetWindowThreadProcessId(tray,&tray_pid); if(tray_pid) AllowSetForegroundWindow(tray_pid);
        COPYDATASTRUCT data{0x4C47,DWORD(command.size()*sizeof(wchar_t)),const_cast<wchar_t*>(command.c_str())};
        DWORD_PTR result=0; if(SendMessageTimeoutW(tray,WM_COPYDATA,0,LPARAM(&data),SMTO_ABORTIFHUNG,2000,&result)) return;
    }
    auto* text=new std::wstring(command); // no tray: this process runs it
    if(!PostMessageW(g_window,msg_do,0,LPARAM(text))) delete text;
}
static bool system_dark() {
    DWORD value=1, size=sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size);
    return value==0;
}
// Unused while the panel keeps one palette (2026-12-22), kept for --window-theme's dark look when a palette returns.
[[maybe_unused]] static bool want_dark() { return g_theme_option==L"dark" || (g_theme_option!=L"light" && system_dark()); }

// The page: XAML text with @key@ for the words of lg_text::xaml_words.
static std::wstring xml_escape(std::wstring const& s) {
    std::wstring out; for(auto c:s) { if(c==L'&') out+=L"&amp;"; else if(c==L'<') out+=L"&lt;"; else if(c==L'>') out+=L"&gt;"; else if(c==L'"') out+=L"&quot;"; else out+=c; }
    return out;
}
static std::wstring fill_words(std::wstring xaml) {
    for(auto const& [key,text]:lg_text::xaml_words) {
        const std::wstring mark=std::wstring(L"@")+key+L"@"; const auto value=xml_escape(text);
        for(size_t at=xaml.find(mark);at!=std::wstring::npos;at=xaml.find(mark,at+value.size())) xaml.replace(at,mark.size(),value);
    }
    return xaml;
}
// Large text (S8): from 150 % text size, the rows of buttons and boxes stand one under another, so that none runs past
// the window's edge. A row is a StackPanel Orientation="Horizontal" Spacing="8" that begins its line (a button's own
// icon-and-text panel sits inside the button's line and stays as it is).
static double text_scale() { try { return winrt::Windows::UI::ViewManagement::UISettings().TextScaleFactor(); } catch(...) { return 1.0; } }
static std::wstring stack_rows(std::wstring xaml) {
    const std::wstring row=L"<StackPanel Orientation=\"Horizontal\" Spacing=\"8\"", stacked=L"<StackPanel Orientation=\"Vertical\" HorizontalAlignment=\"Left\" Spacing=\"8\"";
    for(size_t at=xaml.find(row);at!=std::wstring::npos;at=xaml.find(row,at+1)) {
        size_t b=at; while(b>0 && xaml[b-1]==L' ') --b;
        if(b>0 && xaml[b-1]==L'\n') { xaml.replace(at,row.size(),stacked); }
    }
    return xaml;
}
static std::wstring page_xaml() {
    const bool large=text_scale()>=1.5;
    auto xaml=fill_words(LR"(<Grid xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml">
<Grid.Resources><ResourceDictionary>
  <ResourceDictionary.ThemeDictionaries>
    <!-- One palette (2026-12-22): #F5F7FA page, white sidebar, #3B82F6 accent, translucent white cards,
         #1F2937 words. The same values serve both themes, so the window looks the same on a dark system. -->
    <ResourceDictionary x:Key="Light">
      <SolidColorBrush x:Key="LgCard" Color="#CCFFFFFF"/><SolidColorBrush x:Key="LgCardStroke" Color="#FFE5E7EB"/>
      <SolidColorBrush x:Key="LgSubtle" Color="#FF6B7280"/>
      <SolidColorBrush x:Key="LgBrand" Color="#FF3B82F6"/><SolidColorBrush x:Key="LgBrandText" Color="#FF1F2937"/>
      <SolidColorBrush x:Key="LgBrandBg" Color="#FFFFFFFF"/><SolidColorBrush x:Key="LgBrandBorder" Color="#FFE5E7EB"/>
      <SolidColorBrush x:Key="LgRiskBg" Color="#FFFFF7ED"/><SolidColorBrush x:Key="LgRiskText" Color="#FF92400E"/>
      <SolidColorBrush x:Key="ListViewItemBackgroundPointerOver" Color="#143B82F6"/><SolidColorBrush x:Key="ListViewItemBackgroundPressed" Color="#0C3B82F6"/>
      <SolidColorBrush x:Key="ListViewItemBackgroundSelected" Color="#263B82F6"/><SolidColorBrush x:Key="ListViewItemBackgroundSelectedPointerOver" Color="#333B82F6"/>
      <SolidColorBrush x:Key="ListViewItemBackgroundSelectedPressed" Color="#1F3B82F6"/>
    </ResourceDictionary>
    <ResourceDictionary x:Key="Dark">
      <SolidColorBrush x:Key="LgCard" Color="#CCFFFFFF"/><SolidColorBrush x:Key="LgCardStroke" Color="#FFE5E7EB"/>
      <SolidColorBrush x:Key="LgSubtle" Color="#FF6B7280"/>
      <SolidColorBrush x:Key="LgBrand" Color="#FF3B82F6"/><SolidColorBrush x:Key="LgBrandText" Color="#FF1F2937"/>
      <SolidColorBrush x:Key="LgBrandBg" Color="#FFFFFFFF"/><SolidColorBrush x:Key="LgBrandBorder" Color="#FFE5E7EB"/>
      <SolidColorBrush x:Key="LgRiskBg" Color="#FFFFF7ED"/><SolidColorBrush x:Key="LgRiskText" Color="#FF92400E"/>
      <SolidColorBrush x:Key="ListViewItemBackgroundPointerOver" Color="#143B82F6"/><SolidColorBrush x:Key="ListViewItemBackgroundPressed" Color="#0C3B82F6"/>
      <SolidColorBrush x:Key="ListViewItemBackgroundSelected" Color="#263B82F6"/><SolidColorBrush x:Key="ListViewItemBackgroundSelectedPointerOver" Color="#333B82F6"/>
      <SolidColorBrush x:Key="ListViewItemBackgroundSelectedPressed" Color="#1F3B82F6"/>
    </ResourceDictionary>
    <!-- High contrast (S8): the system's own colours; the list keeps the framework's high-contrast look. -->
    <ResourceDictionary x:Key="HighContrast">
      <SolidColorBrush x:Key="LgCard" Color="{ThemeResource SystemColorWindowColor}"/><SolidColorBrush x:Key="LgCardStroke" Color="{ThemeResource SystemColorWindowTextColor}"/>
      <SolidColorBrush x:Key="LgSubtle" Color="{ThemeResource SystemColorWindowTextColor}"/>
      <SolidColorBrush x:Key="LgBrand" Color="{ThemeResource SystemColorWindowTextColor}"/><SolidColorBrush x:Key="LgBrandText" Color="{ThemeResource SystemColorWindowTextColor}"/>
      <SolidColorBrush x:Key="LgBrandBg" Color="{ThemeResource SystemColorWindowColor}"/><SolidColorBrush x:Key="LgBrandBorder" Color="{ThemeResource SystemColorWindowTextColor}"/>
      <SolidColorBrush x:Key="LgRiskBg" Color="{ThemeResource SystemColorWindowColor}"/><SolidColorBrush x:Key="LgRiskText" Color="{ThemeResource SystemColorWindowTextColor}"/>
    </ResourceDictionary>
  </ResourceDictionary.ThemeDictionaries>
  <SolidColorBrush x:Key="LgText" Color="#FF1F2937"/>
  <SolidColorBrush x:Key="LgSidebar" Color="#FFFFFFFF"/>
  <SolidColorBrush x:Key="LgPageBg" Color="#FFF5F7FA"/>
  <SolidColorBrush x:Key="LgAccentSoft" Color="#1F3B82F6"/>
  <!-- The framework's own accent, moved to #3B82F6 so sliders, switches and accent buttons match the page. -->
  <Color x:Key="SystemAccentColor">#FF3B82F6</Color>
  <Color x:Key="SystemAccentColorLight1">#FF60A5FA</Color>
  <Color x:Key="SystemAccentColorLight2">#FF93C5FD</Color>
  <Color x:Key="SystemAccentColorLight3">#FFBFDBFE</Color>
  <Color x:Key="SystemAccentColorDark1">#FF2563EB</Color>
  <Color x:Key="SystemAccentColorDark2">#FF1D4ED8</Color>
  <Color x:Key="SystemAccentColorDark3">#FF1E40AF</Color>
  <SolidColorBrush x:Key="SystemControlHighlightAccentBrush" Color="#FF3B82F6"/>
  <SolidColorBrush x:Key="SystemControlHighlightAltAccentBrush" Color="#FF3B82F6"/>
  <SolidColorBrush x:Key="SystemControlForegroundAccentBrush" Color="#FF3B82F6"/>
  <SolidColorBrush x:Key="SystemControlBackgroundAccentBrush" Color="#FF3B82F6"/>
  <Style TargetType="TextBlock"><Setter Property="Foreground" Value="{ThemeResource LgText}"/></Style>
  <Style TargetType="Slider"><Setter Property="Foreground" Value="#FF3B82F6"/></Style>
  <Style TargetType="Button"><Setter Property="CornerRadius" Value="4"/><Setter Property="Padding" Value="12,5,12,6"/></Style>
  <Style x:Key="LgPlain" TargetType="Button"><Setter Property="CornerRadius" Value="4"/><Setter Property="Padding" Value="12,5,12,6"/></Style>
  <Style x:Key="LgAccent" TargetType="Button" BasedOn="{StaticResource AccentButtonStyle}"><Setter Property="CornerRadius" Value="6"/><Setter Property="Padding" Value="12,5,12,6"/>
    <Setter Property="Background" Value="#FF3B82F6"/><Setter Property="Foreground" Value="#FFFFFFFF"/></Style>
  <Style TargetType="ComboBox"><Setter Property="CornerRadius" Value="4"/><Setter Property="MinWidth" Value="220"/></Style>
  <Style TargetType="TextBox"><Setter Property="CornerRadius" Value="4"/></Style>
  <Style TargetType="ListViewItem"><Setter Property="CornerRadius" Value="4"/><Setter Property="MinHeight" Value="38"/></Style>
  <Style x:Key="LgCardBorder" TargetType="Border"><Setter Property="Background" Value="{ThemeResource LgCard}"/>
    <Setter Property="BorderBrush" Value="{ThemeResource LgCardStroke}"/><Setter Property="BorderThickness" Value="1"/>
    <Setter Property="CornerRadius" Value="8"/><Setter Property="Padding" Value="16,12,16,14"/></Style>
  <Style x:Key="LgCardTitle" TargetType="TextBlock"><Setter Property="FontWeight" Value="SemiBold"/><Setter Property="FontSize" Value="15"/><Setter Property="Margin" Value="0,0,0,4"/></Style>
  <Style x:Key="LgPageTitle" TargetType="TextBlock"><Setter Property="FontWeight" Value="SemiBold"/><Setter Property="FontSize" Value="26"/><Setter Property="Margin" Value="2,0,0,2"/></Style>
  <Style x:Key="LgHint" TargetType="TextBlock"><Setter Property="Foreground" Value="{ThemeResource LgSubtle}"/><Setter Property="TextWrapping" Value="Wrap"/><Setter Property="FontSize" Value="12.5"/></Style>
</ResourceDictionary></Grid.Resources>
<Grid.RowDefinitions><RowDefinition Height="Auto"/><RowDefinition Height="*"/></Grid.RowDefinitions>
<Grid.ColumnDefinitions><ColumnDefinition Width="Auto" MinWidth="232"/><ColumnDefinition Width="*"/></Grid.ColumnDefinitions>
<Border Grid.ColumnSpan="2" Padding="20,13,20,13" Background="{ThemeResource LgBrandBg}" BorderBrush="{ThemeResource LgBrandBorder}" BorderThickness="0,0,0,1">
  <StackPanel Orientation="Horizontal" Spacing="12">
    <Image x:Name="BrandIcon" Width="38" Height="38" Stretch="Uniform" VerticalAlignment="Center" AutomationProperties.Name="@app@"/>
    <StackPanel VerticalAlignment="Center" Spacing="0">
      <TextBlock Text="@app@" FontSize="21" FontWeight="SemiBold" Foreground="{ThemeResource LgBrandText}" TextWrapping="NoWrap"/>
      <TextBlock Text="@brand_sub@" FontSize="12" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap"/>
    </StackPanel>
  </StackPanel>
</Border>
<Border Grid.Row="1" Background="{ThemeResource LgSidebar}" BorderBrush="{ThemeResource LgCardStroke}" BorderThickness="0,0,1,0">
<StackPanel Padding="10,12,6,10" Spacing="6">
  <ListView x:Name="Nav" SelectionMode="Single" AutomationProperties.Name="页面">
    <ListViewItem x:Name="NavSetup" AutomationProperties.Name="@nav_setup@"><StackPanel Orientation="Horizontal" Spacing="11"><Border x:Name="Pill0" Width="3" Height="16" CornerRadius="1.5" Background="{ThemeResource LgBrand}" Opacity="0" VerticalAlignment="Center"/><FontIcon Glyph="&#xE896;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="16"/><TextBlock Text="@nav_setup@"/></StackPanel></ListViewItem>
    <ListViewItem AutomationProperties.Name="@nav_status@"><StackPanel Orientation="Horizontal" Spacing="11"><Border x:Name="Pill1" Width="3" Height="16" CornerRadius="1.5" Background="{ThemeResource LgBrand}" Opacity="0" VerticalAlignment="Center"/><FontIcon Glyph="&#xE9D9;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="16"/><TextBlock Text="@nav_status@"/></StackPanel></ListViewItem>
    <ListViewItem AutomationProperties.Name="@nav_surfaces@"><StackPanel Orientation="Horizontal" Spacing="11"><Border x:Name="Pill2" Width="3" Height="16" CornerRadius="1.5" Background="{ThemeResource LgBrand}" Opacity="0" VerticalAlignment="Center"/><FontIcon Glyph="&#xE771;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="16"/><TextBlock Text="@nav_surfaces@"/></StackPanel></ListViewItem>
    <ListViewItem AutomationProperties.Name="@nav_look@"><StackPanel Orientation="Horizontal" Spacing="11"><Border x:Name="Pill3" Width="3" Height="16" CornerRadius="1.5" Background="{ThemeResource LgBrand}" Opacity="0" VerticalAlignment="Center"/><FontIcon Glyph="&#xE790;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="16"/><TextBlock Text="@nav_look@"/></StackPanel></ListViewItem>
    <ListViewItem AutomationProperties.Name="@nav_dwm@"><StackPanel Orientation="Horizontal" Spacing="11"><Border x:Name="Pill4" Width="3" Height="16" CornerRadius="1.5" Background="{ThemeResource LgBrand}" Opacity="0" VerticalAlignment="Center"/><FontIcon Glyph="&#xE7F4;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="16"/><TextBlock Text="@nav_dwm@"/></StackPanel></ListViewItem>
    <ListViewItem x:Name="NavAbout" AutomationProperties.Name="@nav_about@"><StackPanel Orientation="Horizontal" Spacing="11"><Border x:Name="Pill5" Width="3" Height="16" CornerRadius="1.5" Background="{ThemeResource LgBrand}" Opacity="0" VerticalAlignment="Center"/><FontIcon Glyph="&#xE946;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="16"/><TextBlock Text="@nav_about@"/></StackPanel></ListViewItem>
  </ListView>
  <Border Height="1" Margin="6,10,6,4" Background="{ThemeResource LgCardStroke}"/>
  <ToggleSwitch x:Name="SideStartup" Header="@sidebar_startup@" OnContent="@on_short@" OffContent="@off_short@" MinWidth="0" HorizontalAlignment="Stretch" AutomationProperties.Name="@sidebar_startup@"/>
</StackPanel>
</Border>
<Grid x:Name="PageHost" Grid.Row="1" Grid.Column="1">
<ScrollViewer VerticalScrollBarVisibility="Auto" Padding="18,16,24,20">
<Grid>
  <StackPanel x:Name="PageStatus" Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch">
    <TextBlock Text="@status_title@" Style="{StaticResource LgPageTitle}"/>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="10">
      <Grid ColumnSpacing="14">
        <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="Auto"/></Grid.ColumnDefinitions>
        <StackPanel Spacing="4" VerticalAlignment="Center">
          <StackPanel Orientation="Horizontal" Spacing="10">
            <TextBlock x:Name="StateDot" Text="&#x25CF;" FontSize="18" VerticalAlignment="Center" Foreground="{ThemeResource LgBrand}"/>
            <TextBlock x:Name="StateText" FontSize="22" FontWeight="SemiBold" VerticalAlignment="Center"/>
          </StackPanel>
          <TextBlock x:Name="StateNote" Style="{StaticResource LgHint}"/>
        </StackPanel>
        <StackPanel Grid.Column="1" VerticalAlignment="Center" Spacing="1">
          <TextBlock Text="@master_switch@" Style="{StaticResource LgHint}" HorizontalAlignment="Center"/>
          <ToggleSwitch x:Name="MasterSwitch" OnContent="@on_short@" OffContent="@off_short@" MinWidth="0" HorizontalAlignment="Center" AutomationProperties.Name="@master_switch@"/>
        </StackPanel>
      </Grid>
      <Border Background="{ThemeResource LgBrandBg}" BorderBrush="{ThemeResource LgBrandBorder}" BorderThickness="1" CornerRadius="6" Padding="12,8,12,10">
        <StackPanel Spacing="2">
          <TextBlock Text="@components_title@" Style="{StaticResource LgCardTitle}"/>
          <Grid ColumnSpacing="10" MinHeight="40">
            <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="Auto"/><ColumnDefinition Width="Auto"/></Grid.ColumnDefinitions>
            <TextBlock Text="@comp_taskbar@" VerticalAlignment="Center"/>
            <TextBlock x:Name="CompTaskbarNote" Grid.Column="1" VerticalAlignment="Center" Style="{StaticResource LgHint}"/>
            <ToggleSwitch x:Name="CompTaskbar" Grid.Column="2" MinWidth="0" OnContent="" OffContent="" IsHitTestVisible="False" IsTabStop="False" VerticalAlignment="Center" AutomationProperties.Name="@comp_taskbar@"/>
          </Grid>
          <Grid ColumnSpacing="10" MinHeight="40">
            <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="Auto"/><ColumnDefinition Width="Auto"/></Grid.ColumnDefinitions>
            <TextBlock Text="@comp_notifications@" VerticalAlignment="Center"/>
            <TextBlock x:Name="CompNotificationsNote" Grid.Column="1" VerticalAlignment="Center" Style="{StaticResource LgHint}"/>
            <ToggleSwitch x:Name="CompNotifications" Grid.Column="2" MinWidth="0" OnContent="" OffContent="" IsHitTestVisible="False" IsTabStop="False" VerticalAlignment="Center" AutomationProperties.Name="@comp_notifications@"/>
          </Grid>
          <Grid ColumnSpacing="10" MinHeight="40">
            <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="Auto"/><ColumnDefinition Width="Auto"/></Grid.ColumnDefinitions>
            <TextBlock Text="@comp_start@" VerticalAlignment="Center"/>
            <TextBlock x:Name="CompStartNote" Grid.Column="1" VerticalAlignment="Center" Style="{StaticResource LgHint}"/>
            <ToggleSwitch x:Name="CompStart" Grid.Column="2" MinWidth="0" OnContent="" OffContent="" IsHitTestVisible="False" IsTabStop="False" VerticalAlignment="Center" AutomationProperties.Name="@comp_start@"/>
          </Grid>
          <TextBlock Text="@comp_note@" Style="{StaticResource LgHint}" Margin="0,2,0,0"/>
        </StackPanel>
      </Border>
      <TextBlock x:Name="BusyText" Style="{StaticResource LgHint}"/>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <Button x:Name="RetryButton" Content="@retry@" AutomationProperties.Name="@retry@"/>
      </StackPanel>
    </StackPanel></Border>
    <TextBlock Text="@runtime_title@" Style="{StaticResource LgCardTitle}" Margin="2,2,0,0"/>
    <StackPanel x:Name="Cards" Spacing="12"/>
    <StackPanel Orientation="Horizontal" Spacing="8">
      <Button x:Name="LogsButton" Content="@logs@" AutomationProperties.Name="@logs@"/>
      <Button x:Name="DumpsButton" Content="@dumps@" AutomationProperties.Name="@dumps@"/>
      <Button x:Name="ReportButton" Content="@report@" AutomationProperties.Name="@report@"/>
    </StackPanel>
  </StackPanel>
  <StackPanel x:Name="PageSurfaces" Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch" Visibility="Collapsed">
    <TextBlock Text="@surfaces_title@" Style="{StaticResource LgPageTitle}"/>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="4">
      <TextBlock Text="@surfaces@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@surfaces_hint@" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap" Margin="0,0,0,6"/>
      <StackPanel x:Name="SurfaceRows" Spacing="2"/>
      <ComboBox x:Name="ExplorerMode" Header="@explorer_mode@" AutomationProperties.Name="@explorer_mode@" Margin="0,8,0,0">
        <x:String>@mode_glass@</x:String><x:String>@mode_fake@</x:String>
      </ComboBox>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="2">
      <TextBlock Text="@shell_targets@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@shell_targets_hint@" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap" Margin="0,0,0,6"/>
      <ToggleSwitch x:Name="ShellSearch" Header="@shell_search@" AutomationProperties.Name="@shell_search@"/>
      <TextBlock Text="@shell_search_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/>
      <ToggleSwitch x:Name="ShellBanners" Header="@shell_banners@" AutomationProperties.Name="@shell_banners@"/>
      <TextBlock Text="@shell_banners_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/>
      <ToggleSwitch x:Name="ShellJumplists" Header="@shell_jumplists@" AutomationProperties.Name="@shell_jumplists@"/>
      <TextBlock Text="@shell_jumplists_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="10">
      <TextBlock Text="@profiles@" Style="{StaticResource LgCardTitle}"/>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <ComboBox x:Name="ProfileBox" AutomationProperties.Name="@profile@"/>
        <Button x:Name="ProfileUse" Style="{StaticResource LgAccent}" Content="@use@" AutomationProperties.Name="@use@"/>
        <Button x:Name="ProfileDelete" Content="@delete@" AutomationProperties.Name="@delete@"/>
      </StackPanel>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <TextBox x:Name="ProfileName" PlaceholderText="@profile_name@" Width="240" AutomationProperties.Name="配置名称"/>
        <Button x:Name="ProfileSave" Content="@save_as@" AutomationProperties.Name="@save_as@"/>
        <Button x:Name="ProfileRename" Content="@rename_to@" AutomationProperties.Name="@rename_to@"/>
      </StackPanel>
      <TextBlock x:Name="ProfileHint" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="12">
      <TextBlock Text="@behaviour@" Style="{StaticResource LgCardTitle}"/>
      <ComboBox x:Name="BackdropBox" Header="@backdrop@" AutomationProperties.Name="@backdrop@">
        <x:String>@auto@</x:String><x:String>@live@</x:String><x:String>@still@</x:String>
      </ComboBox>
      <ToggleSwitch x:Name="RecordingSwitch" Header="@recording@" AutomationProperties.Name="录屏时保持静态背景"/>
      <ComboBox x:Name="ThemeBox" Header="@theme@" AutomationProperties.Name="@theme@">
        <x:String>@theme_system@</x:String><x:String>@theme_dark@</x:String><x:String>@theme_light@</x:String>
      </ComboBox>
      <ComboBox x:Name="QualityBox" Header="@quality@" AutomationProperties.Name="@quality@">
        <x:String>@visual_first@</x:String><x:String>@power_saver@</x:String><x:String>@custom@</x:String>
      </ComboBox>
      <ToggleSwitch x:Name="BatterySwitch" Header="@battery@" AutomationProperties.Name="@battery@"/>
    </StackPanel></Border>
  </StackPanel>
  <StackPanel x:Name="PageDwm" Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch" Visibility="Collapsed">
    <TextBlock Text="@advanced_title@" Style="{StaticResource LgPageTitle}"/>
    <TextBlock Text="@advanced_hint@" Style="{StaticResource LgHint}"/>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@advanced_perf@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@fps_label@" FontWeight="SemiBold"/>
      <TextBlock x:Name="FpsNote" Style="{StaticResource LgHint}"/>
      <TextBlock Text="@advanced_autohide@" FontWeight="SemiBold" Margin="0,8,0,0"/>
      <StackPanel x:Name="AdvancedAutoHide" Spacing="2"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@dwm_title@" Style="{StaticResource LgCardTitle}"/>
      <Border Background="{ThemeResource LgRiskBg}" BorderBrush="{ThemeResource LgRiskText}" BorderThickness="1" CornerRadius="6" Padding="10,8">
        <Grid ColumnSpacing="8">
          <Grid.ColumnDefinitions><ColumnDefinition Width="Auto"/><ColumnDefinition Width="*"/></Grid.ColumnDefinitions>
          <FontIcon Glyph="&#xE7BA;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14" Foreground="{ThemeResource LgRiskText}" VerticalAlignment="Top" Margin="0,2,0,0"/>
          <TextBlock Grid.Column="1" Text="@dwm_risk@" Foreground="{ThemeResource LgRiskText}" TextWrapping="Wrap"/>
        </Grid>
      </Border>
      <TextBlock Text="@dwm_state@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@dwm_intro@" Style="{StaticResource LgHint}"/>
      <TextBlock x:Name="DwmState" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
      <TextBlock x:Name="DwmResult" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
      <TextBlock x:Name="DwmDetails" FontSize="12" FontFamily="Cascadia Mono, Consolas" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
      <StackPanel Orientation="Horizontal"><Button x:Name="DwmRefresh" Content="@dwm_refresh@" AutomationProperties.Name="@dwm_refresh@"/></StackPanel>
    </StackPanel></Border>
    <Border x:Name="DwmMissing" Style="{StaticResource LgCardBorder}" Visibility="Collapsed"><StackPanel Spacing="4">
      <TextBlock Text="@dwm_missing_title@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@dwm_missing@" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
    </StackPanel></Border>
    <StackPanel x:Name="DwmControls" Spacing="12">
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="2">
      <TextBlock Text="@dwm_switches@" Style="{StaticResource LgCardTitle}"/>
      <Grid ColumnSpacing="10" MinHeight="48">
        <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="Auto"/><ColumnDefinition Width="Auto"/></Grid.ColumnDefinitions>
        <StackPanel VerticalAlignment="Center" Margin="0,4,0,4"><TextBlock Text="@dwm_switch@"/><TextBlock Text="@dwm_switch_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/></StackPanel>
        <FontIcon Grid.Column="1" Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14" Opacity="0.8" VerticalAlignment="Center"/>
        <ToggleSwitch x:Name="DwmSwitch" Grid.Column="2" OnContent="" OffContent="" MinWidth="0" VerticalAlignment="Center" AutomationProperties.Name="@dwm_switch@"/>
      </Grid>
      <Grid ColumnSpacing="10" MinHeight="48">
        <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="Auto"/><ColumnDefinition Width="Auto"/></Grid.ColumnDefinitions>
        <StackPanel VerticalAlignment="Center" Margin="0,4,0,4"><TextBlock Text="@title_bars@"/><TextBlock Text="@title_bars_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/></StackPanel>
        <FontIcon Grid.Column="1" Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14" Opacity="0.8" VerticalAlignment="Center"/>
        <ToggleSwitch x:Name="TitleSwitch" Grid.Column="2" OnContent="" OffContent="" MinWidth="0" VerticalAlignment="Center" AutomationProperties.Name="@title_bars@"/>
      </Grid>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="2">
      <TextBlock Text="@dwm_look@" Style="{StaticResource LgCardTitle}"/>
      <Grid ColumnSpacing="10" MinHeight="48">
        <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="200"/><ColumnDefinition Width="Auto" MinWidth="40"/><ColumnDefinition Width="56"/></Grid.ColumnDefinitions>
        <StackPanel VerticalAlignment="Center" Margin="0,4,0,4"><TextBlock Text="@dwm_blur@"/><TextBlock Text="@dwm_blur_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/></StackPanel>
        <Slider x:Name="DwmBlur" Grid.Column="1" Minimum="1" Maximum="29" StepFrequency="0.5" SmallChange="0.5" LargeChange="2" VerticalAlignment="Center" AutomationProperties.Name="@dwm_blur@"/>
        <TextBlock x:Name="DwmBlurValue" Grid.Column="2" VerticalAlignment="Center" HorizontalAlignment="Right"/>
      </Grid>
      <Grid ColumnSpacing="10" MinHeight="48">
        <Grid.ColumnDefinitions><ColumnDefinition Width="*"/><ColumnDefinition Width="200"/><ColumnDefinition Width="Auto" MinWidth="40"/><ColumnDefinition Width="56"/></Grid.ColumnDefinitions>
        <StackPanel VerticalAlignment="Center" Margin="0,4,0,4"><TextBlock Text="@dwm_frost@"/><TextBlock Text="@dwm_frost_hint@" FontSize="12" Opacity="0.75" TextWrapping="Wrap"/></StackPanel>
        <Slider x:Name="DwmFrost" Grid.Column="1" Minimum="1" Maximum="16" StepFrequency="0.5" SmallChange="0.5" LargeChange="2" VerticalAlignment="Center" AutomationProperties.Name="@dwm_frost@"/>
        <TextBlock x:Name="DwmFrostValue" Grid.Column="2" VerticalAlignment="Center" HorizontalAlignment="Right"/>
        <ToggleSwitch x:Name="DwmFrostOn" Grid.Column="3" OnContent="" OffContent="" MinWidth="0" VerticalAlignment="Center" AutomationProperties.Name="开启额外磨砂"/>
      </Grid>
      <StackPanel Orientation="Horizontal" Spacing="8" Margin="0,8,0,0">
        <Button x:Name="DwmApply" Style="{StaticResource LgAccent}" AutomationProperties.Name="@dwm_apply@"><StackPanel Orientation="Horizontal" Spacing="8"><FontIcon Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14"/><TextBlock Text="@dwm_apply@"/></StackPanel></Button>
        <Button x:Name="DwmLookDefault" AutomationProperties.Name="@dwm_look_default@"><StackPanel Orientation="Horizontal" Spacing="8"><FontIcon Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14"/><TextBlock Text="@dwm_look_default@"/></StackPanel></Button>
      </StackPanel>
      <TextBlock Text="@dwm_look_hint@" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap" Margin="0,6,0,0"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@dwm_rules@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@dwm_rules_hint@" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap"/>
      <StackPanel x:Name="DwmRuleRows" Spacing="2"/>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <ComboBox x:Name="RuleKind" MinWidth="200" AutomationProperties.Name="@rule_kind@"><x:String>@rule_except@</x:String><x:String>@rule_take@</x:String></ComboBox>
        <ComboBox x:Name="RuleBy" MinWidth="200" AutomationProperties.Name="@rule_by@"><x:String>@rule_exe@</x:String><x:String>@rule_class@</x:String><x:String>@rule_package@</x:String></ComboBox>
      </StackPanel>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <TextBox x:Name="RuleValue" Width="300" PlaceholderText="@rule_value@" AutomationProperties.Name="规则内容"/>
        <Button x:Name="RuleAdd" Content="@rule_add@" AutomationProperties.Name="@rule_add@"/>
      </StackPanel>
      <TextBlock x:Name="RuleHint" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@dwm_crash@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@dwm_crash_hint@" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap"/>
      <StackPanel Orientation="Horizontal"><Button x:Name="DwmClearCrash" AutomationProperties.Name="@dwm_clear_crash@"><StackPanel Orientation="Horizontal" Spacing="8"><FontIcon Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14"/><TextBlock Text="@dwm_clear_crash@"/></StackPanel></Button></StackPanel>
    </StackPanel></Border>
    </StackPanel>
  </StackPanel>
  <StackPanel x:Name="PageSetup" Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch" Visibility="Collapsed">
    <TextBlock Text="@setup_title@" Style="{StaticResource LgPageTitle}"/>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@setup_intro@" TextWrapping="Wrap"/>
      <StackPanel Orientation="Horizontal"><Button x:Name="SetupDisclosure" Content="@read_disclosure@" AutomationProperties.Name="@read_disclosure@"/></StackPanel>
      <TextBlock x:Name="SetupChecks" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
      <Button x:Name="SetupPwshDownload" Content="@setup_pwsh_download@" AutomationProperties.Name="@setup_pwsh_download@" Visibility="Collapsed"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@setup_taskbar@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@setup_taskbar_hint@" Foreground="{ThemeResource LgSubtle}" TextWrapping="Wrap"/>
      <CheckBox x:Name="ConsentDiag" AutomationProperties.Name="ConsentDiag"><TextBlock Text="@consent_diag@" TextWrapping="Wrap"/></CheckBox>
      <CheckBox x:Name="ConsentCapture" AutomationProperties.Name="ConsentCapture"><TextBlock Text="@consent_capture@" TextWrapping="Wrap"/></CheckBox>
      <CheckBox x:Name="ConsentBackground" AutomationProperties.Name="ConsentBackground"><TextBlock Text="@consent_background@" TextWrapping="Wrap"/></CheckBox>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@setup_shell@" Style="{StaticResource LgCardTitle}"/>
      <CheckBox x:Name="ConsentShell" IsChecked="True" AutomationProperties.Name="ConsentShell"><TextBlock Text="@consent_shell@" TextWrapping="Wrap"/></CheckBox>
      <StackPanel Margin="28,0,0,0" Spacing="4">
        <CheckBox x:Name="ConsentFlyouts" IsChecked="True" AutomationProperties.Name="ConsentFlyouts"><TextBlock Text="@consent_flyouts@" TextWrapping="Wrap"/></CheckBox>
        <CheckBox x:Name="ConsentBanners" IsChecked="True" AutomationProperties.Name="ConsentBanners"><TextBlock Text="@consent_banners@" TextWrapping="Wrap"/></CheckBox>
        <CheckBox x:Name="ConsentJumpLists" IsChecked="True" AutomationProperties.Name="ConsentJumpLists"><TextBlock Text="@consent_jumplists@" TextWrapping="Wrap"/></CheckBox>
      </StackPanel>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock Text="@setup_dwm@" Style="{StaticResource LgCardTitle}"/>
      <CheckBox x:Name="ConsentDwm" AutomationProperties.Name="ConsentDwm"><TextBlock Text="@consent_dwm@" TextWrapping="Wrap"/></CheckBox>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <ComboBox x:Name="SetupFps" Header="@setup_fps@" AutomationProperties.Name="@setup_fps@" MinWidth="160">
        <x:String>30</x:String><x:String>60</x:String><x:String>120</x:String><x:String>144</x:String><x:String>240</x:String>
      </ComboBox>
      <StackPanel Orientation="Horizontal" Margin="0,8,0,0">
        <Button x:Name="SetupGo" Style="{StaticResource LgAccent}" AutomationProperties.Name="@setup_go@"><StackPanel Orientation="Horizontal" Spacing="8"><FontIcon x:Name="SetupShield" Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14" Visibility="Collapsed"/><TextBlock Text="@setup_go@"/></StackPanel></Button>
      </StackPanel>
      <TextBlock x:Name="SetupNote" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
    </StackPanel></Border>
  </StackPanel>
  <StackPanel x:Name="PageAbout" Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch" Visibility="Collapsed">
    <TextBlock Text="@about_title@" Style="{StaticResource LgPageTitle}"/>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
      <TextBlock x:Name="AboutVersion" Style="{StaticResource LgCardTitle}"/>
      <TextBlock x:Name="AboutBuilds" FontSize="12" TextWrapping="Wrap" IsTextSelectionEnabled="True"/>
      <TextBlock Text="@about_intro@" Style="{StaticResource LgHint}"/>
      <TextBlock Text="@about_privacy@" Style="{StaticResource LgHint}"/>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <Button x:Name="AboutDisclosure" Content="@read_disclosure@" AutomationProperties.Name="@read_disclosure@"/>
        <Button x:Name="AboutFolder" Content="@open_folder@" AutomationProperties.Name="@open_folder@"/>
        <Button x:Name="AboutGitHub" Content="@about_github@" AutomationProperties.Name="@about_github@"/>
      </StackPanel>
      <StackPanel Orientation="Horizontal" Spacing="8">
        <Button x:Name="AboutCheckUpdate" Content="@about_check_update@" AutomationProperties.Name="@about_check_update@"/>
        <Button x:Name="AboutUpdateDownload" Content="@about_update_download@" AutomationProperties.Name="@about_update_download@" Style="{StaticResource LgAccent}" Visibility="Collapsed"/>
      </StackPanel>
      <TextBlock x:Name="AboutUpdateNote" TextWrapping="Wrap" IsTextSelectionEnabled="True" Visibility="Collapsed"/>
    </StackPanel></Border>
    <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="4">
      <TextBlock Text="@about_license_title@" Style="{StaticResource LgCardTitle}"/>
      <TextBlock Text="@about_license@" Style="{StaticResource LgHint}" FontSize="11" Opacity="0.8"/>
    </StackPanel></Border>
        <StackPanel Spacing="6" Margin="2,2,0,0">
      <HyperlinkButton x:Name="UninstallStart" Content="@uninstall_link@" AutomationProperties.Name="@uninstall_link@" FontSize="12" Padding="0" Foreground="{ThemeResource LgSubtle}"/>
      <StackPanel x:Name="UninstallConfirm" Spacing="8" Visibility="Collapsed" MaxWidth="560" HorizontalAlignment="Left">
        <TextBlock Text="@uninstall_confirm@" TextWrapping="Wrap" FontSize="12"/>
        <StackPanel Orientation="Horizontal" Spacing="8">
          <Button x:Name="UninstallYes" Style="{StaticResource LgAccent}" AutomationProperties.Name="@uninstall_yes@"><StackPanel Orientation="Horizontal" Spacing="8"><FontIcon Glyph="&#xEA18;" FontFamily="Segoe Fluent Icons, Segoe MDL2 Assets" FontSize="14"/><TextBlock Text="@uninstall_yes@"/></StackPanel></Button>
          <Button x:Name="UninstallNo" Content="@cancel@" AutomationProperties.Name="@cancel@"/>
        </StackPanel>
      </StackPanel>
      <TextBlock x:Name="UninstallNote" TextWrapping="Wrap" FontSize="11" Foreground="{ThemeResource LgSubtle}"/>
    </StackPanel>
  </StackPanel>
</Grid>
</ScrollViewer>
<Grid x:Name="PageLook" Visibility="Collapsed" Padding="18,16,4,12">
  <Grid.RowDefinitions><RowDefinition Height="Auto"/><RowDefinition Height="*"/></Grid.RowDefinitions>
  <StackPanel x:Name="LookFixed" Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch">
    <TextBlock Text="@look_title@" Style="{StaticResource LgPageTitle}"/>
    <TextBlock Text="@look_hint@" Style="{StaticResource LgHint}"/>
  </StackPanel>
  <ScrollViewer Grid.Row="1" VerticalScrollBarVisibility="Auto" Padding="0,12,16,0">
    <StackPanel Spacing="12" MaxWidth="780" HorizontalAlignment="Stretch">
      <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="8">
        <TextBlock Text="@look_quick@" Style="{StaticResource LgCardTitle}"/>
        <TextBlock Text="@look_quick_hint@" Style="{StaticResource LgHint}"/>
        <StackPanel Orientation="Horizontal" Spacing="8">
          <Button x:Name="PresetClear" Style="{StaticResource LgPlain}" Content="@preset_clear@" AutomationProperties.Name="@preset_clear@"/>
          <Button x:Name="PresetBalanced" Style="{StaticResource LgAccent}" Content="@preset_balanced@" AutomationProperties.Name="@preset_balanced@"/>
          <Button x:Name="PresetSharp" Style="{StaticResource LgPlain}" Content="@preset_sharp@" AutomationProperties.Name="@preset_sharp@"/>
        </StackPanel>
        <TextBlock x:Name="PresetNote" Text="@preset_note@" Style="{StaticResource LgHint}"/>
        <StackPanel x:Name="LookQuick" Spacing="2"/>
      </StackPanel></Border>
      <Border Style="{StaticResource LgCardBorder}"><StackPanel Spacing="10">
        <TextBlock x:Name="LookProfile" Style="{StaticResource LgCardTitle}"/>
        <StackPanel Orientation="Horizontal" Spacing="8">
          <Button x:Name="LookRound" Content="@corners_round@" AutomationProperties.Name="@corners_round@"/>
          <Button x:Name="LookClassic" Content="@corners_classic@" AutomationProperties.Name="@corners_classic@"/>
        </StackPanel>
        <TextBlock Text="@corners_hint@" Style="{StaticResource LgHint}"/>
        <StackPanel Orientation="Horizontal" Spacing="8" Margin="0,4,0,0">
          <Button x:Name="LookRevert" Content="@look_revert@" AutomationProperties.Name="@look_revert@"/>
          <Button x:Name="LookDefaults" Content="@look_defaults@" AutomationProperties.Name="@look_defaults@"/>
        </StackPanel>
        <TextBlock Text="@look_buttons_hint@" Style="{StaticResource LgHint}"/>
        <StackPanel Orientation="Horizontal" Spacing="8" Margin="0,4,0,0">
          <TextBox x:Name="LookName" PlaceholderText="@profile_name@" Width="240" AutomationProperties.Name="新配置名称"/>
          <Button x:Name="LookSave" Style="{StaticResource LgAccent}" Content="@save_look@" AutomationProperties.Name="@save_look@"/>
        </StackPanel>
        <TextBlock x:Name="LookNote" Style="{StaticResource LgHint}"/>
      </StackPanel></Border>
      <StackPanel x:Name="LookGroups" Spacing="12"/>
    </StackPanel>
  </ScrollViewer>
</Grid>
</Grid>
</Grid>)");
    return large ? stack_rows(xaml) : xaml;
}

// A row of the Look page: its key (an index of lg_look::keys), the value it shows (the state's, or what was set here)
// and its controls.
struct LookRow {
    size_t key{}; float value{};
    wuxc::Grid row{nullptr}; wuxc::Slider slider{nullptr}; wuxc::ComboBox combo{nullptr}; wuxc::ToggleSwitch toggle{nullptr};
    wuxc::TextBox box{nullptr}; wuxc::Button reset{nullptr};
    // A small preview beside each row (2026-12-22): the wallpaper behind the key's effect, and the white the key puts on it.
    wuxc::Border swatch{nullptr}; wuxc::Border swatch_fill{nullptr};
};
// The window's controls, made and used only on the window's thread.
struct Ui {
    wux::Hosting::WindowsXamlManager manager{nullptr};
    wux::Hosting::DesktopWindowXamlSource source{nullptr};
    winrt::com_ptr<IDesktopWindowXamlSourceNative2> native; HWND island{};
    wux::FrameworkElement root{nullptr};
    wuxc::ListView nav{nullptr}; wuxc::StackPanel page_status{nullptr}, page_surfaces{nullptr}, cards{nullptr}, surface_rows{nullptr};
    wuxc::Image brand_icon{nullptr};
    wuxc::ToggleSwitch master_switch{nullptr}, side_startup{nullptr}, comp_taskbar{nullptr}, comp_notifications{nullptr}, comp_start{nullptr};
    wuxc::HyperlinkButton uninstall_start{nullptr};
    wuxc::TextBlock comp_taskbar_note{nullptr}, comp_notifications_note{nullptr}, comp_start_note{nullptr};
    wuxc::TextBlock state_dot{nullptr}, state_text{nullptr}, state_note{nullptr}, busy{nullptr}, profile_hint{nullptr}, fps_note{nullptr};
    wuxc::Button retry{nullptr}, logs{nullptr}, dumps{nullptr}, report{nullptr}, use{nullptr}, del{nullptr}, save{nullptr}, rename{nullptr};
    std::vector<wuxc::TextBlock> card_bodies;
    std::vector<wuxc::ToggleSwitch> switches; std::vector<wuxc::TextBlock> switch_notes;
    wuxc::ComboBox explorer_mode{nullptr}, profile_box{nullptr}, backdrop{nullptr}, theme{nullptr}, quality{nullptr};
    wuxc::ToggleSwitch recording{nullptr}, battery{nullptr};
    wuxc::TextBox profile_name{nullptr};
    std::vector<Profile> profiles; bool keeper_alive{}; bool updating{}; bool dark{};
    // The Look page.
    wuxc::Grid page_look{nullptr}; wuxc::StackPanel look_fixed{nullptr}, look_groups{nullptr}, look_quick{nullptr}; wuxc::TextBlock look_profile{nullptr}, look_note{nullptr}, preset_note{nullptr};
    // The Look page's live preview (2026-12-22; real wallpaper and icons 2026-12-23): acrylic taskbar, its frost, its
    // words, and the round drop that follows the pointer inside the bar.
    wuxc::Border preview_bar{nullptr}, preview_fill{nullptr}, preview_haze{nullptr}, preview_sheen{nullptr};
    wuxc::Grid preview_drop{nullptr};
    wuxc::TextBlock preview_title{nullptr}, preview_sub{nullptr}; wuxc::StackPanel preview_icons{nullptr};
    wuxc::Button preset_clear{nullptr}, preset_balanced{nullptr}, preset_sharp{nullptr};
    wuxc::Button look_round{nullptr}, look_classic{nullptr}, look_revert{nullptr}, look_defaults{nullptr}, look_save{nullptr};
    wuxc::TextBox look_name{nullptr};
    std::vector<LookRow> look_rows; bool can{}, custom_quality{};
    // The DWM page.
    wuxc::StackPanel page_dwm{nullptr}, dwm_controls{nullptr}, dwm_rule_rows{nullptr}, advanced_auto_hide{nullptr}; wux::FrameworkElement dwm_missing{nullptr};
    wuxc::TextBlock dwm_state{nullptr}, dwm_result{nullptr}, dwm_details{nullptr}, dwm_blur_value{nullptr}, dwm_frost_value{nullptr}, rule_hint{nullptr};
    wuxc::ToggleSwitch dwm_switch{nullptr}, title_switch{nullptr}, dwm_frost_on{nullptr};
    wuxc::Slider dwm_blur{nullptr}, dwm_frost{nullptr};
    wuxc::Button dwm_refresh{nullptr}, dwm_apply{nullptr}, dwm_look_default{nullptr}, rule_add{nullptr}, dwm_clear_crash{nullptr};
    wuxc::ComboBox rule_kind{nullptr}, rule_by{nullptr}; wuxc::TextBox rule_value{nullptr};
    std::vector<std::wstring> dwm_rules; bool dwm_can{};
    // The Set up and About pages.
    wuxc::StackPanel page_setup{nullptr}, page_about{nullptr}, uninstall_confirm{nullptr}; wuxc::ListViewItem nav_setup{nullptr};
    wuxc::TextBlock setup_checks{nullptr}, setup_note{nullptr}, about_version{nullptr}, about_builds{nullptr}, about_update_note{nullptr}, uninstall_note{nullptr};
    wuxc::CheckBox consent_diag{nullptr}, consent_capture{nullptr}, consent_background{nullptr}, consent_shell{nullptr}, consent_flyouts{nullptr},
        consent_banners{nullptr}, consent_jumplists{nullptr}, consent_dwm{nullptr};
    wuxc::ComboBox setup_fps{nullptr}; wux::FrameworkElement setup_shield{nullptr};
    wuxc::Button setup_disclosure{nullptr}, setup_go{nullptr}, setup_pwsh_download{nullptr}, about_disclosure{nullptr}, about_folder{nullptr}, about_github{nullptr}, about_check_update{nullptr}, about_update_download{nullptr}, uninstall_yes{nullptr}, uninstall_no{nullptr};
    bool was_set_up{};
    std::vector<wux::FrameworkElement> pills; bool high_contrast{}; // S8: the page list's accent bars; high contrast on
    wuxc::ToggleSwitch shell_search{nullptr}, shell_banners{nullptr}, shell_jumplists{nullptr};
};
static Ui* g_ui{};

template<class T> static T named(wchar_t const* name) { return g_ui->root.FindName(name).as<T>(); }

static bool high_contrast() { HIGHCONTRASTW hc{}; hc.cbSize=sizeof(hc); return SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON); }
static winrt::Windows::UI::Color sys_color(int index) { const COLORREF c=GetSysColor(index); return {255,GetRValue(c),GetGValue(c),GetBValue(c)}; }
static void apply_theme() {
    auto& ui=*g_ui; ui.dark=false; ui.high_contrast=high_contrast();
    // One palette (2026-12-22): the page is #F5F7FA whatever the system theme is, so the title bar is light too.
    const BOOL dark=FALSE; DwmSetWindowAttribute(g_hwnd,20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/,&dark,sizeof(dark));
    try { wux::Application::Current().RequestedTheme(wux::ApplicationTheme::Light); } catch(...) {}
    ui.root.RequestedTheme(wux::ElementTheme::Light);
    // High contrast (S8): the theme's own window colour, no glass; XAML takes its high-contrast resources itself.
    if(ui.high_contrast) ui.root.as<wuxc::Panel>().Background(wux::Media::SolidColorBrush(sys_color(COLOR_WINDOW)));
    else ui.root.as<wuxc::Panel>().Background(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{255,0xF5,0xF7,0xFA}));
    // The window's own icon, for its title bar and Alt+Tab.
    const UINT dpi=GetDpiForWindow(g_hwnd);
    for(auto [which,metric]:{std::pair{ICON_SMALL,SM_CXSMICON},std::pair{ICON_BIG,SM_CXICON}}) {
        const HICON icon=make_icon(GetSystemMetricsForDpi(metric,dpi));
        if(const HICON old=reinterpret_cast<HICON>(SendMessageW(g_hwnd,WM_SETICON,which,LPARAM(icon)))) DestroyIcon(old);
    }
}

// The pages, in the list's order (S7: Set up first, shown only while nothing is set up; About last).
enum Page : int { page_setup=0, page_status, page_surfaces, page_look, page_dwm, page_about };
static void show_page(int index) {
    if(index<0) index=page_status;
    for(size_t i=0;i<g_ui->pills.size();++i) g_ui->pills[i].Opacity(int(i)==index ? 1.0 : 0.0);
    auto shown=[index](int page){ return index==page ? wux::Visibility::Visible : wux::Visibility::Collapsed; };
    g_ui->page_setup.Visibility(shown(page_setup)); g_ui->page_status.Visibility(shown(page_status)); g_ui->page_surfaces.Visibility(shown(page_surfaces));
    g_ui->page_look.Visibility(shown(page_look)); g_ui->page_dwm.Visibility(shown(page_dwm)); g_ui->page_about.Visibility(shown(page_about));
    if(index==page_dwm && !g_dwm_seen) { g_dwm_seen=true; read_dwm_details(); }
    // Revert's look: the one when the Look page first opened.
    if(index==page_look && !g_look_snapshot) { std::lock_guard lock(g_view_lock); g_look_opened=g_view.state.style; g_look_snapshot=true; }
}

// ---- The Look page (S5)
// Sending: a change is sent at once if the last went 100 ms ago or more; otherwise it waits with the others for the
// 100 ms mark, and they go as one command.
static void look_flush() {
    if(g_look_timer) { KillTimer(g_hwnd,timer_look); g_look_timer=false; }
    if(g_look_dirty.empty()) return;
    std::wstring line=L"look"; for(auto const& [key,value]:g_look_dirty) line+=L" "+key+L"="+value;
    g_look_dirty.clear(); g_look_sent=GetTickCount64(); send(line);
}
static void look_send_soon() {
    const ULONGLONG now=GetTickCount64(); g_look_hold_until=now+1500;
    if(now-g_look_sent>=100) look_flush();
    else if(!g_look_timer) g_look_timer=SetTimer(g_hwnd,timer_look,UINT(100-(now-g_look_sent)),nullptr)!=0;
}
// The row's controls set to its value (their events ignored meanwhile). A value box being typed in is left alone.
static void show_row(LookRow& r) {
    auto const& k=lg_look::keys[r.key]; const bool was=g_ui->updating; g_ui->updating=true;
    if(r.slider) {
        if(std::fabs(r.slider.Value()-double(r.value))>1e-6) r.slider.Value(r.value);
        if(r.box.FocusState()==wux::FocusState::Unfocused) r.box.Text(lg_look::value_text(k,r.value));
    }
    if(r.combo) { const int i=int(std::lround(r.value)); if(r.combo.SelectedIndex()!=i) r.combo.SelectedIndex(i); }
    if(r.toggle) { const bool on=r.value>=0.5F; if(r.toggle.IsOn()!=on) r.toggle.IsOn(on); }
    g_ui->updating=was;
}
static int look_preset_match() {
    float roughness=0.0F,tint=0.0F,radius=0.0F,clarity=0.0F;
    for(auto const& r:g_ui->look_rows) {
        const std::wstring_view key=lg_look::keys[r.key].key;
        if(key==L"roughness") roughness=r.value; else if(key==L"tint") tint=r.value;
        else if(key==L"radius") radius=r.value; else if(key==L"text_clarity") clarity=r.value;
    }
    auto almost=[](float a,float b){ return std::fabs(a-b)<0.011F; };
    if(almost(roughness,0.8F) && almost(tint,0.30F) && almost(radius,70.0F) && almost(clarity,0.0F)) return 0;
    if(almost(roughness,1.5F) && almost(tint,0.40F) && almost(radius,70.0F) && almost(clarity,0.5F)) return 1;
    if(almost(roughness,2.4F) && almost(tint,0.45F) && almost(radius,70.0F) && almost(clarity,1.0F)) return 2;
    return -1;
}
static void look_preset_highlight(int which) {
    auto& ui=*g_ui; static int shown=-2;
    if(!ui.preset_clear || !ui.preset_balanced || !ui.preset_sharp || which==shown) return;
    shown=which;
    const auto accent=ui.root.Resources().Lookup(winrt::box_value(L"LgAccent")).as<wux::Style>();
    const auto plain=ui.root.Resources().Lookup(winrt::box_value(L"LgPlain")).as<wux::Style>();
    ui.preset_clear.Style(which==0 ? accent : plain);
    ui.preset_balanced.Style(which==1 ? accent : plain);
    ui.preset_sharp.Style(which==2 ? accent : plain);
}
// What follows from the rows' values: the hyperbolic profile's rows shown or not, each reset and Revert enabled when
// there is something to go back to; Follow only with the custom quality (the two profiles keep it on).
static void look_marks() {
    auto& ui=*g_ui; const lg_style::GlassStyle defaults{}; bool hyperbolic=true, changed=false;
    for(auto const& r:ui.look_rows) if(std::wstring_view(lg_look::keys[r.key].key)==L"profile") hyperbolic=std::lround(r.value)==3;
    for(auto& r:ui.look_rows) {
        auto const& k=lg_look::keys[r.key]; const auto now=lg_look::value_text(k,r.value);
        r.row.Visibility(k.hyperbolic_only && !hyperbolic ? wux::Visibility::Collapsed : wux::Visibility::Visible);
        const bool enabled=ui.can && (std::wstring_view(k.key)!=L"follow" || ui.custom_quality);
        if(r.slider) { r.slider.IsEnabled(enabled); r.box.IsEnabled(enabled); }
        if(r.combo) r.combo.IsEnabled(enabled);
        if(r.toggle) r.toggle.IsEnabled(enabled);
        r.reset.IsEnabled(enabled && now!=lg_look::value_text(k,k.get(defaults)));
        if(g_look_snapshot && now!=lg_look::value_text(k,k.get(g_look_opened))) changed=true;
    }
    ui.look_revert.IsEnabled(ui.can && changed);
    look_preset_highlight(look_preset_match());
}
// The Look page's previews (2026-12-22): the top scene is the design's wallpaper (#667EEA to #764BA2) with the
// taskbar on it as glass and a drop above it; each row carries a small tile of that wallpaper under its own
// effect. Both are drawn from the rows' values, so a slider changes them while it moves.
static float look_value(std::wstring_view key,float fallback) {
    if(!g_ui) return fallback;
    for(auto const& r:g_ui->look_rows) if(std::wstring_view(lg_look::keys[r.key].key)==key) return r.value;
    return fallback;
}
static void preview_refresh() {
    auto& ui=*g_ui; if(!ui.preview_bar) return;
    const float roughness=look_value(L"roughness",1.5F),tint=look_value(L"tint",0.40F);
    const float clarity=look_value(L"text_clarity",0.5F),radius=look_value(L"radius",70.0F);
    // Blur: how far the glass carries the wallpaper away (the frost inside the bar). Tint: how much white it holds.
    const float frost=std::clamp(roughness/8.0F,0.0F,1.0F);
    const float white=std::clamp(0.10F+tint*1.15F,0.10F,0.62F);
    if(auto brush=ui.preview_fill.Background().try_as<wux::Media::AcrylicBrush>())
        brush.TintOpacity(double(white));
    ui.preview_haze.Opacity(double(std::clamp(0.08F+frost*0.55F,0.0F,0.70F)));
    const double clear=double(std::clamp(0.50F+clarity*0.50F,0.0F,1.0F));
    ui.preview_title.Opacity(clear); ui.preview_sub.Opacity(clear*0.85);
    const double round=6.0+std::clamp(double(radius)/70.0,0.0,1.6)*8.0;
    for(auto* edge:{&ui.preview_bar,&ui.preview_fill,&ui.preview_haze,&ui.preview_sheen})
        edge->CornerRadius(wux::CornerRadius{round,round,round,round});
}
static void swatch_refresh(LookRow& r) {
    if(!r.swatch_fill) return;
    auto const& k=lg_look::keys[r.key];
    float t{};
    if(k.kind==lg_look::Kind::slider) t=(k.max>k.min) ? (r.value-k.min)/(k.max-k.min) : 0.0F;
    else t=r.value>=0.5F ? 1.0F : 0.15F;
    t=std::clamp(t,0.0F,1.0F);
    if(auto brush=r.swatch_fill.Background().try_as<wux::Media::SolidColorBrush>())
        brush.Color(winrt::Windows::UI::Color{static_cast<unsigned char>(std::lround(30.0F+200.0F*t)),255,255,255});
}
// A value set here: shown, and on its way.
static void look_set(LookRow& r,float value,bool send_now=true) {
    auto const& k=lg_look::keys[r.key]; r.value=value; show_row(r);
    swatch_refresh(r); preview_refresh();
    g_look_dirty[k.key]=lg_look::value_text(k,value);
    if(send_now) { look_send_soon(); look_marks(); }
}
static LookRow* look_row(wchar_t const* key) {
    for(auto& r:g_ui->look_rows) if(std::wstring_view(lg_look::keys[r.key].key)==key) return &r;
    return nullptr;
}
// Every row to a style's value (Revert, Defaults), the changed ones as one command.
static void look_set_all(lg_style::GlassStyle const& style,bool look_keys_only) {
    for(auto& r:g_ui->look_rows) {
        auto const& k=lg_look::keys[r.key]; if(look_keys_only && !k.look) continue;
        const float value=k.get(style);
        if(lg_look::value_text(k,value)!=lg_look::value_text(k,r.value)) look_set(r,value,false);
    }
    look_send_soon(); look_marks();
}
// The three presets only write existing style keys (roughness, tint, radius) plus the shell text_clarity key.
// All other rows are sent at their current values as well, so a preset never resets detailed parameters.
static void look_preset(int which) {
    struct Val { wchar_t const* key; float value; };
    static constexpr Val clear_vals[]={{L"roughness",0.8F},{L"tint",0.30F},{L"radius",70.0F},{L"text_clarity",0.0F}};
    static constexpr Val balanced_vals[]={{L"roughness",1.5F},{L"tint",0.40F},{L"radius",70.0F},{L"text_clarity",0.5F}};
    static constexpr Val sharp_vals[]={{L"roughness",2.4F},{L"tint",0.45F},{L"radius",70.0F},{L"text_clarity",1.0F}};
    const Val* vals=which==0 ? clear_vals : which==1 ? balanced_vals : sharp_vals;
    const size_t count=which==0 ? std::size(clear_vals) : which==1 ? std::size(balanced_vals) : std::size(sharp_vals);
    for(auto& r:g_ui->look_rows) {
        auto const& k=lg_look::keys[r.key];
        float value=r.value;
        for(size_t i=0;i<count;++i) if(std::wstring_view(k.key)==vals[i].key) value=vals[i].value;
        r.value=value; show_row(r); swatch_refresh(r);
        g_look_dirty[k.key]=lg_look::value_text(k,value);
    }
    preview_refresh();
    look_send_soon(); look_marks();
    if(g_ui && g_ui->preset_note) {
        wchar_t const* token=which==0 ? L"preset_clear" : which==1 ? L"preset_balanced" : L"preset_sharp";
        g_ui->preset_note.Text(lg_text::preset_applied+lg_text::look_word(token));
    }
}
// A value typed into a slider's box: taken when it is a number (kept in the range), or the box shows the value again.
static void look_typed(size_t index) {
    if(!g_ui || g_ui->updating || index>=g_ui->look_rows.size()) return;
    auto& r=g_ui->look_rows[index]; auto const& k=lg_look::keys[r.key];
    float value{}; const std::wstring text(r.box.Text());
    if(lg_look::parse(k,text,value) && lg_look::value_text(k,value)!=lg_look::value_text(k,r.value)) look_set(r,value);
    const bool was=g_ui->updating; g_ui->updating=true; r.box.Text(lg_look::value_text(k,r.value)); g_ui->updating=was;
}
// The design's wallpaper (2026-12-22): #667EEA at the top left to #764BA2 at the bottom right.
static wux::Media::LinearGradientBrush wallpaper_brush() {
    wux::Media::LinearGradientBrush brush;
    brush.StartPoint({0.0F,0.0F}); brush.EndPoint({1.0F,1.0F});
    wux::Media::GradientStop first,second; first.Offset(0.0); first.Color({255,0x66,0x7E,0xEA});
    second.Offset(1.0); second.Color({255,0x76,0x4B,0xA2});
    brush.GradientStops().Append(first); brush.GradientStops().Append(second);
    return brush;
}
// ---- The real preview (2026-12-23): the desktop's own wallpaper, the pinned taskbar's own icons, XAML's acrylic.
// Nothing is fetched and no process is started: the wallpaper path comes from SystemParametersInfo, the icons from the
// per-user pinned folder, their PNGs cached once under %LOCALAPPDATA%\GlassGlow\preview-icons.
static std::wstring preview_wallpaper_path() {
    wchar_t path[MAX_PATH+16]{};
    if(!SystemParametersInfoW(SPI_GETDESKWALLPAPER,MAX_PATH+16,path,0)) return {};
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES) return {};
    return std::wstring(path);
}
static winrt::Windows::Foundation::Uri preview_file_uri(std::wstring const& path) {
    std::wstring uri=L"file:///";
    for(wchar_t c:path) uri+=(c==L'\\' ? L'/' : c);
    return winrt::Windows::Foundation::Uri(winrt::hstring(uri));
}
static wux::Media::Brush preview_scene_brush(std::wstring const& wallpaper) {
    if(!wallpaper.empty()) {
        try {
            wux::Media::Imaging::BitmapImage image;
            image.DecodePixelWidth(1200);
            image.CreateOptions(wux::Media::Imaging::BitmapCreateOptions::IgnoreImageCache);
            image.UriSource(preview_file_uri(wallpaper));
            wux::Media::ImageBrush brush; brush.ImageSource(image); brush.Stretch(wux::Media::Stretch::UniformToFill);
            return brush;
        } catch(...) {}
    }
    return wallpaper_brush();
}
static unsigned int preview_crc32(unsigned int crc,unsigned char const* data,size_t length) {
    static unsigned int table[256]{}; static bool ready{};
    if(!ready) { for(unsigned int i=0;i<256;++i) { unsigned int c=i; for(int k=0;k<8;++k) c=(c&1U) ? 0xEDB88320U^(c>>1U) : c>>1U; table[i]=c; } ready=true; }
    crc^=0xFFFFFFFFU;
    for(size_t i=0;i<length;++i) crc=table[(crc^data[i])&0xFFU]^(crc>>8U);
    return crc^0xFFFFFFFFU;
}
static unsigned int preview_adler32(unsigned char const* data,size_t length) {
    unsigned int a=1,b=0;
    for(size_t i=0;i<length;++i) { a=(a+data[i])%65521U; b=(b+a)%65521U; }
    return (b<<16U)|a;
}
static void preview_png_chunk(std::vector<unsigned char>& out,char const* type,unsigned char const* data,size_t length) {
    const unsigned int size=static_cast<unsigned int>(length);
    out.push_back(static_cast<unsigned char>(size>>24)); out.push_back(static_cast<unsigned char>(size>>16));
    out.push_back(static_cast<unsigned char>(size>>8)); out.push_back(static_cast<unsigned char>(size));
    std::vector<unsigned char> block(type,type+4);
    if(length) block.insert(block.end(),data,data+length);
    out.insert(out.end(),block.begin(),block.end());
    const unsigned int crc=preview_crc32(0,block.data(),block.size());
    out.push_back(static_cast<unsigned char>(crc>>24)); out.push_back(static_cast<unsigned char>(crc>>16));
    out.push_back(static_cast<unsigned char>(crc>>8)); out.push_back(static_cast<unsigned char>(crc));
}
// A PNG of the buffer as it stands (no compressor here: zlib's stored blocks, so a 32 px icon is a few kB).
static bool preview_write_png(std::wstring const& path,unsigned int width,unsigned int height,std::vector<unsigned char> const& rgba) {
    if(width==0 || height==0 || rgba.size()!=size_t(width)*size_t(height)*4) return false;
    std::vector<unsigned char> raw; raw.reserve(size_t(height)*(size_t(width)*4+1));
    for(unsigned int y=0;y<height;++y) {
        raw.push_back(0);
        const unsigned char* row=rgba.data()+size_t(y)*size_t(width)*4;
        raw.insert(raw.end(),row,row+size_t(width)*4);
    }
    std::vector<unsigned char> zlib{0x78,0x01};
    size_t offset=0;
    do {
        const size_t take=std::min<size_t>(65535,raw.size()-offset);
        const bool last=offset+take>=raw.size();
        zlib.push_back(last ? 1 : 0);
        zlib.push_back(static_cast<unsigned char>(take&0xFFU)); zlib.push_back(static_cast<unsigned char>((take>>8)&0xFFU));
        const unsigned short complement=static_cast<unsigned short>(~take);
        zlib.push_back(static_cast<unsigned char>(complement&0xFFU)); zlib.push_back(static_cast<unsigned char>((complement>>8)&0xFFU));
        zlib.insert(zlib.end(),raw.begin()+static_cast<std::ptrdiff_t>(offset),raw.begin()+static_cast<std::ptrdiff_t>(offset+take));
        offset+=take;
    } while(offset<raw.size());
    const unsigned int adler=preview_adler32(raw.data(),raw.size());
    for(int shift=24;shift>=0;shift-=8) zlib.push_back(static_cast<unsigned char>((adler>>shift)&0xFFU));
    std::vector<unsigned char> out{0x89,'P','N','G',0x0D,0x0A,0x1A,0x0A};
    unsigned char header[13]{};
    header[0]=static_cast<unsigned char>(width>>24); header[1]=static_cast<unsigned char>(width>>16);
    header[2]=static_cast<unsigned char>(width>>8); header[3]=static_cast<unsigned char>(width);
    header[4]=static_cast<unsigned char>(height>>24); header[5]=static_cast<unsigned char>(height>>16);
    header[6]=static_cast<unsigned char>(height>>8); header[7]=static_cast<unsigned char>(height);
    header[8]=8; header[9]=6;
    preview_png_chunk(out,"IHDR",header,13);
    preview_png_chunk(out,"IDAT",zlib.data(),zlib.size());
    preview_png_chunk(out,"IEND",nullptr,0);
    const HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    const bool ok=WriteFile(file,out.data(),static_cast<DWORD>(out.size()),&written,nullptr) && written==out.size();
    CloseHandle(file);
    return ok;
}
// The bar shows Windows' own icons (2026-12-23): Explorer, Settings, Notepad, Task Manager, Calculator, Command Prompt.
static std::vector<std::wstring> preview_system_icons(size_t limit) {
    std::vector<std::wstring> found;
    wchar_t windir[MAX_PATH+16]{};
    if(!GetEnvironmentVariableW(L"WINDIR",windir,MAX_PATH+16)) return found;
    const std::wstring dir(windir);
    for(auto const& relative:{std::wstring(L"\\explorer.exe"),std::wstring(L"\\ImmersiveControlPanel\\SystemSettings.exe"),
            std::wstring(L"\\System32\\notepad.exe"),std::wstring(L"\\System32\\Taskmgr.exe"),
            std::wstring(L"\\System32\\calc.exe"),std::wstring(L"\\System32\\WindowsPowerShell\\v1.0\\powershell.exe")}) {
        if(found.size()>=limit) break;
        const std::wstring full=dir+relative;
        if(GetFileAttributesW(full.c_str())!=INVALID_FILE_ATTRIBUTES) found.push_back(full);
    }
    return found;
}
static std::wstring preview_icon_cache_dir() {
    wchar_t base[MAX_PATH+16]{};
    if(!GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH+16)) return {};
    const std::wstring root=std::wstring(base)+L"\\GlassGlow", parent=root+L"\\preview-icons", folder=parent+L"\\v3";
    CreateDirectoryW(root.c_str(),nullptr); CreateDirectoryW(parent.c_str(),nullptr); CreateDirectoryW(folder.c_str(),nullptr);
    return folder;
}
static HBITMAP preview_shortcut_bitmap(std::wstring const& shortcut,int size) {
    HBITMAP bitmap=nullptr;
    winrt::com_ptr<IShellItemImageFactory> factory;
    if(SUCCEEDED(SHCreateItemFromParsingName(shortcut.c_str(),nullptr,winrt::guid_of<IShellItemImageFactory>(),factory.put_void()))) {
        if(factory) {
            const SIZE want{size,size};
            if(FAILED(factory->GetImage(want,static_cast<SIIGBF>(SIIGBF_ICONONLY|SIIGBF_BIGGERSIZEOK),&bitmap))) bitmap=nullptr;
            if(bitmap) return bitmap;
        }
    }
    HICON icon=nullptr;
    if(ExtractIconExW(shortcut.c_str(),0,&icon,nullptr,1)>0 && icon) {
        ICONINFO info{};
        if(GetIconInfo(icon,&info)) { bitmap=info.hbmColor; if(info.hbmMask) DeleteObject(info.hbmMask); }
        DestroyIcon(icon);
    }
    return bitmap;
}
static bool preview_write_icon_png(std::wstring const& shortcut,std::wstring const& png) {
    const HBITMAP bitmap=preview_shortcut_bitmap(shortcut,32);
    if(!bitmap) return false;
    BITMAP measure{};
    if(!GetObjectW(bitmap,sizeof(measure),&measure) || measure.bmWidth<=0 || measure.bmHeight<=0) { DeleteObject(bitmap); return false; }
    const unsigned int width=static_cast<unsigned int>(measure.bmWidth), height=static_cast<unsigned int>(measure.bmHeight);
    std::vector<unsigned char> pixels(size_t(width)*size_t(height)*4,0);
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=static_cast<LONG>(width);
    info.bmiHeader.biHeight=-static_cast<LONG>(height);
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    const HDC dc=CreateCompatibleDC(nullptr);
    const int lines=GetDIBits(dc,bitmap,0,height,pixels.data(),&info,DIB_RGB_COLORS);
    DeleteDC(dc); DeleteObject(bitmap);
    if(lines<=0) return false;
    bool alpha=false; for(size_t i=3;i<pixels.size();i+=4) if(pixels[i]) { alpha=true; break; }
    for(size_t i=0;i<pixels.size();i+=4) { std::swap(pixels[i],pixels[i+2]); if(!alpha) pixels[i+3]=255; }
    return preview_write_png(png,width,height,pixels);
}
static void build_look() {
    auto& ui=*g_ui; const lg_style::GlassStyle defaults{};
    const auto card_style=ui.root.Resources().Lookup(winrt::box_value(L"LgCardBorder")).as<wux::Style>();
    const auto title_style=ui.root.Resources().Lookup(winrt::box_value(L"LgCardTitle")).as<wux::Style>();
    auto column=[](wuxc::Grid const& grid,wux::GridLength width){ wuxc::ColumnDefinition c; c.Width(width); grid.ColumnDefinitions().Append(c); };
    auto is_quick=[](std::wstring_view key){ return key==L"text_clarity" || key==L"roughness" || key==L"radius"; };
    auto is_advanced=[](std::wstring_view key){ return key==L"auto_hide"; };
    // The live preview at the top of the page (2026-12-22; the desktop's own wallpaper and the pinned apps' own icons
    // since 2026-12-23): acrylic glass over the real picture, and the round drop that follows the pointer in the bar.
    {
        const auto hint_style=ui.root.Resources().Lookup(winrt::box_value(L"LgHint")).as<wux::Style>();
        wuxc::Border card; card.Style(card_style); wuxc::StackPanel panel; panel.Spacing(8);
        wuxc::TextBlock head; head.Text(L"实时预览"); head.Style(title_style);
        wuxc::TextBlock hint; hint.Style(hint_style);
        hint.Text(L"用你自己的桌面壁纸和任务栏固定的应用做场景，玻璃条是亚克力：模糊看霜感，tint 看白度，清晰度看字，圆角看弧度；鼠标放到玻璃条上，水滴跟着走");
        const std::wstring wallpaper=preview_wallpaper_path(), cache=preview_icon_cache_dir();
        wuxc::Border scene; scene.Height(176); scene.CornerRadius(wux::CornerRadius{12,12,12,12});
        scene.BorderThickness(wux::ThicknessHelper::FromLengths(1,1,1,1));
        scene.BorderBrush(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{64,255,255,255}));
        scene.Background(preview_scene_brush(wallpaper));
        wuxc::Grid stage;
        wuxc::Border bar; bar.Height(58); bar.VerticalAlignment(wux::VerticalAlignment::Bottom);
        bar.Margin(wux::ThicknessHelper::FromLengths(14,0,14,14));
        wuxc::Grid inside;
        wuxc::Border fill; fill.CornerRadius(wux::CornerRadius{14,14,14,14}); fill.Height(58);
        wux::Media::AcrylicBrush acrylic;
        acrylic.BackgroundSource(wux::Media::AcrylicBackgroundSource::Backdrop);
        acrylic.TintColor(winrt::Windows::UI::Color{255,255,255,255});
        acrylic.TintOpacity(0.40); acrylic.FallbackColor(winrt::Windows::UI::Color{210,120,132,196});
        fill.Background(acrylic);
        inside.Children().Append(fill);
        wux::Media::LinearGradientBrush haze_brush; haze_brush.StartPoint({0.0F,0.0F}); haze_brush.EndPoint({0.0F,1.0F});
        wux::Media::GradientStop h1,h2; h1.Offset(0.0); h1.Color({240,255,255,255}); h2.Offset(1.0); h2.Color({110,255,255,255});
        haze_brush.GradientStops().Append(h1); haze_brush.GradientStops().Append(h2);
        wuxc::Border haze; haze.Height(58); haze.CornerRadius(wux::CornerRadius{14,14,14,14}); haze.Background(haze_brush); haze.Opacity(0.42);
        inside.Children().Append(haze);
        wuxc::Border sheen; sheen.Height(20); sheen.VerticalAlignment(wux::VerticalAlignment::Top);
        sheen.CornerRadius(wux::CornerRadius{14,14,6,6});
        sheen.Background(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{56,255,255,255})); sheen.Opacity(0.5);
        inside.Children().Append(sheen);
        wuxc::StackPanel content; content.Orientation(wuxc::Orientation::Horizontal); content.Spacing(10);
        content.VerticalAlignment(wux::VerticalAlignment::Center); content.Margin(wux::ThicknessHelper::FromLengths(14,0,14,0));
        // The system's own apps at 26 px: their PNGs are cached once, and only if one cannot be read do the plain chips
        // stay, so the bar never ends up empty.
        wuxc::StackPanel icons; icons.Orientation(wuxc::Orientation::Horizontal); icons.Spacing(10);
        icons.VerticalAlignment(wux::VerticalAlignment::Center);
        std::wstring icon_names;
        for(auto const& shortcut:preview_system_icons(6)) {
            const size_t slash=shortcut.find_last_of(L'\\'), dot=shortcut.find_last_of(L'.');
            const size_t from=slash==std::wstring::npos?0:slash+1, to=dot==std::wstring::npos?shortcut.size():dot;
            if(to<=from) continue;
            const std::wstring stem=shortcut.substr(from,to-from);
            std::wstring png;
            if(!cache.empty()) {
                png=cache+L"\\"+stem+L".png";
                if(GetFileAttributesW(png.c_str())==INVALID_FILE_ATTRIBUTES) preview_write_icon_png(shortcut,png);
            }
            if(png.empty() || GetFileAttributesW(png.c_str())==INVALID_FILE_ATTRIBUTES) continue;
            wuxc::Image icon; icon.Width(26); icon.Height(26);
            wux::Media::Imaging::BitmapImage image; image.DecodePixelWidth(52); image.UriSource(preview_file_uri(png));
            icon.Source(image);
            icons.Children().Append(icon);
            icon_names+=icon_names.empty()? stem : L", "+stem;
        }
        if(icons.Children().Size()==0) {
            for(int i=0;i<5;++i) {
                wuxc::Border chip; chip.Width(26); chip.Height(26); chip.CornerRadius(wux::CornerRadius{8,8,8,8});
                chip.Background(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{48,255,255,255}));
                icons.Children().Append(chip);
            }
        }
        content.Children().Append(icons);
        wuxc::TextBlock title; title.Text(L"玻光 GlassGlow"); title.FontSize(15); title.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
        title.Foreground(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{255,255,255,255}));
        title.VerticalAlignment(wux::VerticalAlignment::Center);
        wuxc::TextBlock sub; sub.Text(L"任务栏内层玻璃示例"); sub.FontSize(11); sub.Margin(wux::ThicknessHelper::FromLengths(6,0,0,0));
        sub.VerticalAlignment(wux::VerticalAlignment::Center);
        sub.Foreground(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{255,255,255,255}));
        content.Children().Append(title); content.Children().Append(sub);
        inside.Children().Append(content);
        bar.Child(inside);
        // The drop: a 44 px circle, hidden until the pointer is over the bar, then it sits centred on the bar and follows.
        wuxc::Grid drop; drop.Width(44); drop.Height(44); drop.Opacity(0.0); drop.IsHitTestVisible(false);
        drop.HorizontalAlignment(wux::HorizontalAlignment::Left); drop.VerticalAlignment(wux::VerticalAlignment::Bottom);
        drop.Margin(wux::ThicknessHelper::FromLengths(186,0,0,21));
        wux::Media::LinearGradientBrush drop_brush; drop_brush.StartPoint({0.25F,0.10F}); drop_brush.EndPoint({0.75F,0.95F});
        wux::Media::GradientStop d1,d2,d3;
        d1.Offset(0.0); d1.Color({236,255,255,255}); d2.Offset(0.55); d2.Color({150,255,255,255}); d3.Offset(1.0); d3.Color({92,255,255,255});
        drop_brush.GradientStops().Append(d1); drop_brush.GradientStops().Append(d2); drop_brush.GradientStops().Append(d3);
        wux::Shapes::Ellipse body; body.Width(44); body.Height(44); body.Fill(drop_brush);
        wux::Shapes::Ellipse rim; rim.Width(44); rim.Height(44); rim.StrokeThickness(1);
        rim.Stroke(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{235,255,255,255}));
        wux::Shapes::Ellipse shine; shine.Width(12); shine.Height(9);
        shine.Fill(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{250,255,255,255}));
        shine.HorizontalAlignment(wux::HorizontalAlignment::Left); shine.VerticalAlignment(wux::VerticalAlignment::Top);
        shine.Margin(wux::ThicknessHelper::FromLengths(9,8,0,0));
        drop.Children().Append(body); drop.Children().Append(rim); drop.Children().Append(shine);
        // The bar's own children are pictures and words, so their hit testing is patchy: a transparent catcher over the
        // scene takes every move and decides where the drop goes, and the drop itself never takes a pointer.
        wuxc::Border catcher; catcher.Background(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{0,0,0,0}));
        catcher.PointerMoved([drop,bar](IInspectable const&,wux::Input::PointerRoutedEventArgs const& e) {
            // The pointer is read in the bar's own space, so the drop's place never depends on where the scene sits.
            const winrt::Windows::UI::Input::PointerPoint current=e.GetCurrentPoint(bar);
            const auto point=current.Position();
            const double wide=bar.ActualWidth(), high=bar.ActualHeight();
            if(point.X>=0.0 && point.X<=wide && point.Y>=0.0 && point.Y<=high) {
                const double left=14.0+std::clamp(point.X-22.0,0.0,std::max(0.0,wide-44.0));
                drop.Margin(wux::ThicknessHelper::FromLengths(left,0,0,21));
                drop.Opacity(1.0);
            } else drop.Opacity(0.0);
        });
        catcher.PointerExited([drop](IInspectable const&,wux::Input::PointerRoutedEventArgs const&){ drop.Opacity(0.0); });
        stage.Children().Append(bar); stage.Children().Append(catcher); stage.Children().Append(drop);
        scene.Child(stage);
        panel.Children().Append(head); panel.Children().Append(hint); panel.Children().Append(scene);
        card.Child(panel);
        ui.preview_bar=bar; ui.preview_fill=fill; ui.preview_haze=haze; ui.preview_sheen=sheen; ui.preview_drop=drop;
        ui.preview_title=title; ui.preview_sub=sub; ui.preview_icons=icons;
        preview_refresh();
        log_line(L"preview scene: wallpaper "+(wallpaper.empty()? std::wstring(L"gradient fallback") : wallpaper)
            +L"; icons "+(icon_names.empty()? std::wstring(L"none (chips)")
            : std::to_wstring(icons.Children().Size())+L" "+icon_names));
        ui.look_fixed.Children().InsertAt(2,card);
    }
    for(size_t g=0;g<std::size(lg_look::group_keys);++g) {
        bool any_normal=false;
        for(size_t i=0;i<lg_look::key_count;++i) {
            auto const& k=lg_look::keys[i];
            if(size_t(k.group)==g && !is_quick(k.key) && !is_advanced(k.key)) { any_normal=true; break; }
        }
        wuxc::Border card; card.Style(card_style); wuxc::StackPanel panel; panel.Spacing(2);
        wuxc::TextBlock head; head.Text(lg_text::look_word(std::wstring(L"group.")+lg_look::group_keys[g])); head.Style(title_style);
        panel.Children().Append(head);
        for(size_t i=0;i<lg_look::key_count;++i) {
            auto const& k=lg_look::keys[i]; if(size_t(k.group)!=g) continue;
            const size_t index=ui.look_rows.size(); const std::wstring key=k.key, label=lg_text::look_word(key);
            LookRow r; r.key=i; r.value=k.get(defaults);
            wuxc::Grid row; row.MinHeight(48); row.ColumnSpacing(10);
            column(row,wux::GridLengthHelper::FromValueAndType(1,wux::GridUnitType::Star));
            column(row,wux::GridLengthHelper::Auto());
            column(row,wux::GridLengthHelper::FromPixels(200)); column(row,wux::GridLengthHelper::Auto()); column(row,wux::GridLengthHelper::Auto());
            wuxc::StackPanel names; names.VerticalAlignment(wux::VerticalAlignment::Center); names.Margin(wux::ThicknessHelper::FromLengths(0,4,0,4));
            wuxc::TextBlock name; name.Text(label); names.Children().Append(name);
            wuxc::TextBlock hint; hint.Text(lg_text::look_word(key+L".hint")); hint.FontSize(12); hint.Opacity(0.75); hint.TextWrapping(wux::TextWrapping::Wrap);
            names.Children().Append(hint); row.Children().Append(names);
            // The row's own little preview (2026-12-22): the same wallpaper under this key's effect.
            wuxc::Border swatch; swatch.Width(52); swatch.Height(26); swatch.VerticalAlignment(wux::VerticalAlignment::Center);
            swatch.CornerRadius(wux::CornerRadius{7,7,7,7}); swatch.BorderThickness(wux::ThicknessHelper::FromLengths(1,1,1,1));
            swatch.BorderBrush(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{48,255,255,255}));
            swatch.Background(wallpaper_brush());
            wuxc::Border swatch_fill; swatch_fill.CornerRadius(wux::CornerRadius{7,7,7,7});
            swatch_fill.Background(wux::Media::SolidColorBrush(winrt::Windows::UI::Color{120,255,255,255}));
            swatch.Child(swatch_fill); wuxc::Grid::SetColumn(swatch,1);
            row.Children().Append(swatch); r.swatch=swatch; r.swatch_fill=swatch_fill;
            std::wstring default_text;
            if(k.kind==lg_look::Kind::slider) {
                wuxc::Slider slider; slider.Minimum(k.min); slider.Maximum(k.max); slider.StepFrequency(k.step); slider.SmallChange(k.step);
                slider.LargeChange(k.step*10); slider.VerticalAlignment(wux::VerticalAlignment::Center);
                wux::Automation::AutomationProperties::SetName(slider,label); wuxc::Grid::SetColumn(slider,2);
                wuxc::TextBox box; box.MinWidth(76); box.TextAlignment(wux::TextAlignment::Right); box.VerticalAlignment(wux::VerticalAlignment::Center); // MinWidth: grows with large text (S8)
                wux::Automation::AutomationProperties::SetName(box,label+lg_text::look_value); wuxc::Grid::SetColumn(box,3);
                row.Children().Append(slider); row.Children().Append(box); r.slider=slider; r.box=box;
                default_text=lg_look::value_text(k,k.get(defaults));
                // The controls come from the events' senders or the rows by index: a handler that held one would keep
                // the page alive after closing.
                slider.ValueChanged([index](IInspectable const&,wuxc::Primitives::RangeBaseValueChangedEventArgs const& a){
                    if(!g_ui || g_ui->updating) return;
                    auto& r=g_ui->look_rows[index]; auto const& k=lg_look::keys[r.key];
                    r.value=lg_look::snap(k,a.NewValue());
                    const bool was=g_ui->updating; g_ui->updating=true; r.box.Text(lg_look::value_text(k,r.value)); g_ui->updating=was;
                    swatch_refresh(r); preview_refresh();
                    g_look_dirty[k.key]=lg_look::value_text(k,r.value); look_send_soon(); look_marks();
                });
                box.KeyDown([index](IInspectable const&,wux::Input::KeyRoutedEventArgs const& a){ if(a.Key()==winrt::Windows::System::VirtualKey::Enter) { look_typed(index); a.Handled(true); } });
                box.LostFocus([index](IInspectable const&,wux::RoutedEventArgs const&){ look_typed(index); });
            } else if(k.kind==lg_look::Kind::choice) {
                wuxc::ComboBox combo; combo.MinWidth(0); combo.HorizontalAlignment(wux::HorizontalAlignment::Stretch); combo.VerticalAlignment(wux::VerticalAlignment::Center);
                for(int c=0;c<k.count;++c) combo.Items().Append(winrt::box_value(winrt::hstring(lg_text::look_word(key+L"."+std::to_wstring(c)))));
                wux::Automation::AutomationProperties::SetName(combo,label); wuxc::Grid::SetColumn(combo,2); wuxc::Grid::SetColumnSpan(combo,2);
                row.Children().Append(combo); r.combo=combo;
                default_text=lg_text::look_word(key+L"."+std::to_wstring(std::lround(k.get(defaults))));
                combo.SelectionChanged([index](IInspectable const& sender,wuxc::SelectionChangedEventArgs const&){
                    if(!g_ui || g_ui->updating) return; const int c=sender.as<wuxc::ComboBox>().SelectedIndex(); if(c<0) return;
                    auto& r=g_ui->look_rows[index]; r.value=float(c);
                    g_look_dirty[lg_look::keys[r.key].key]=lg_look::keys[r.key].values[c]; look_send_soon(); look_marks();
                });
            } else {
                wuxc::ToggleSwitch toggle; toggle.OnContent(winrt::box_value(winrt::hstring())); toggle.OffContent(winrt::box_value(winrt::hstring())); toggle.MinWidth(0);
                toggle.HorizontalAlignment(wux::HorizontalAlignment::Right); toggle.VerticalAlignment(wux::VerticalAlignment::Center);
                wux::Automation::AutomationProperties::SetName(toggle,label); wuxc::Grid::SetColumn(toggle,2); wuxc::Grid::SetColumnSpan(toggle,2);
                row.Children().Append(toggle); r.toggle=toggle;
                default_text=k.get(defaults)>=0.5F ? lg_text::on_cap : lg_text::off_cap;
                toggle.Toggled([index](IInspectable const& sender,wux::RoutedEventArgs const&){
                    if(!g_ui || g_ui->updating) return; const bool on=sender.as<wuxc::ToggleSwitch>().IsOn();
                    auto& r=g_ui->look_rows[index]; r.value=on ? 1.0F : 0.0F;
                    g_look_dirty[lg_look::keys[r.key].key]=lg_look::keys[r.key].values[on ? 1 : 0]; look_send_soon(); look_marks();
                });
            }
            wuxc::Button reset; wuxc::FontIcon undo; undo.Glyph(L"\xE7A7"); undo.FontSize(14);
            undo.FontFamily(wux::Media::FontFamily(L"Segoe Fluent Icons, Segoe MDL2 Assets")); reset.Content(undo);
            reset.Padding(wux::ThicknessHelper::FromLengths(8,6,8,6)); reset.VerticalAlignment(wux::VerticalAlignment::Center);
            // An icon button: no fill or border until the pointer is on it (a disabled one is only its grey glyph).
            for(auto name:{L"ButtonBackground",L"ButtonBackgroundDisabled",L"ButtonBorderBrush",L"ButtonBorderBrushDisabled"})
                reset.Resources().Insert(winrt::box_value(name),wux::Media::SolidColorBrush(winrt::Windows::UI::Colors::Transparent()));
            wuxc::ToolTipService::SetToolTip(reset,winrt::box_value(winrt::hstring(lg_text::look_default+default_text)));
            wux::Automation::AutomationProperties::SetName(reset,lg_text::look_reset+label); wuxc::Grid::SetColumn(reset,4);
            row.Children().Append(reset); r.reset=reset;
            reset.Click([index](IInspectable const&,wux::RoutedEventArgs const&){
                if(!g_ui) return; auto& r=g_ui->look_rows[index]; look_set(r,lg_look::keys[r.key].get(lg_style::GlassStyle{}));
            });
            r.row=row;
            if(!is_quick(k.key) && !is_advanced(k.key)) panel.Children().Append(row);
            ui.look_rows.push_back(std::move(r));
            show_row(ui.look_rows.back());
        }
        if(any_normal) { card.Child(panel); ui.look_groups.Children().Append(card); }
    }
    for(auto key:{L"text_clarity",L"roughness",L"radius"})
        if(auto* r=look_row(key)) ui.look_quick.Children().Append(r->row);
    if(auto* r=look_row(L"auto_hide")) ui.advanced_auto_hide.Children().Append(r->row);
    for(auto& r:ui.look_rows) swatch_refresh(r);
    preview_refresh();
}

// ---- The DWM page (S6)
static std::wstring dwm_value(double v) { wchar_t t[24]{}; swprintf(t,std::size(t),L"%g",v); return t; }
// The look the sliders would apply, and whether it differs from the saved one.
static std::wstring dwm_look_args() {
    auto& ui=*g_ui;
    return L"blur="+dwm_value(ui.dwm_blur.Value())+L" frost="+(ui.dwm_frost_on.IsOn() ? dwm_value(ui.dwm_frost.Value()) : std::wstring(L"off"));
}
static std::wstring dwm_saved_args(State const& s) {
    return L"blur="+(s.dwm_blur.empty() ? std::wstring(L"4") : s.dwm_blur)+L" frost="+(s.dwm_frost.empty() ? std::wstring(L"15") : s.dwm_frost);
}
static void dwm_look_marks() {
    auto& ui=*g_ui; State s; { std::lock_guard lock(g_view_lock); s=g_view.state; }
    ui.dwm_blur_value.Text(dwm_value(ui.dwm_blur.Value())); ui.dwm_frost_value.Text(ui.dwm_frost_on.IsOn() ? dwm_value(ui.dwm_frost.Value()) : L"关闭");
    ui.dwm_frost.IsEnabled(ui.dwm_can && ui.dwm_frost_on.IsOn());
    ui.dwm_apply.IsEnabled(ui.dwm_can && dwm_look_args()!=dwm_saved_args(s));
}
// A rule as words: "except exe=notepad.exe" is "Leave out: Program (exe=) notepad.exe".
static std::wstring rule_words(std::wstring const& rule) {
    const auto sp=rule.find(L' '); const auto verb=rule.substr(0,sp); const auto what=sp==std::wstring::npos ? std::wstring() : rule.substr(sp+1);
    const auto eq=what.find(L'='); const auto kind=what.substr(0,eq);
    auto word=[](wchar_t const* key){ for(auto const& [k,v]:lg_text::xaml_words) if(std::wstring_view(k)==key) return std::wstring(v); return std::wstring(key); };
    return word(verb==L"take" ? L"rule_take" : L"rule_except")+L": "+word(kind==L"class" ? L"rule_class" : kind==L"package" ? L"rule_package" : L"rule_exe")+L" "+(eq==std::wstring::npos ? what : what.substr(eq+1));
}
static void apply_dwm(View const& v) {
    auto& ui=*g_ui; const auto& s=v.state;
    ui.dwm_missing.Visibility(s.dwm_installed ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    ui.dwm_controls.Visibility(s.dwm_installed ? wux::Visibility::Visible : wux::Visibility::Collapsed);
    ui.dwm_can=s.consent && s.dwm_installed && !g_pwsh.empty() && v.pending==0;
    // The state, from the files and the adapter's events.
    std::wstring state=std::wstring(lg_text::dwm_s_switch)+(s.dwm_on ? lg_text::on_word : lg_text::off_word)+lg_text::dwm_s_in+(s.dwm_in ? lg_text::yes_word : lg_text::no_word);
    if(s.dwm_in && s.dwm_blind) state+=lg_text::dwm_s_blind;
    state+=L"\n"+std::wstring(lg_text::dwm_s_titles)+(s.title_bars ? lg_text::on_word : lg_text::off_word)+lg_text::dwm_s_helper+(s.dwm_helper ? lg_text::dwm_s_running : lg_text::dwm_s_not_running);
    state+=L"\n"+std::wstring(lg_text::dwm_s_look)+(s.dwm_blur.empty() ? L"4" : s.dwm_blur)+lg_text::dwm_s_frost+(s.dwm_frost.empty() ? L"15" : s.dwm_frost)+(s.dwm_blur.empty() && s.dwm_frost.empty() ? lg_text::dwm_s_defaults : L"");
    state+=L"\n"+std::wstring(lg_text::dwm_s_rules)+std::to_wstring(s.dwm_rules.size());
    ui.dwm_state.Text(state);
    std::wstring said=v.dwm_result;
    if(said.find(L"not approved")!=std::wstring::npos) said=lg_text::dwm_declined+said;
    ui.dwm_result.Text(said.empty() ? std::wstring() : lg_text::dwm_last+said);
    ui.dwm_result.Visibility(said.empty() ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    ui.dwm_details.Text(v.dwm_details); ui.dwm_details.Visibility(v.dwm_details.empty() ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    // The switches and the look: what is saved, unless a change made here is on its way (or the look moved here).
    const bool hold=v.pending>0 || GetTickCount64()<g_hold_until;
    if(!hold) { ui.dwm_switch.IsOn(s.dwm_on); ui.title_switch.IsOn(s.title_bars); }
    if(!hold && !g_dwm_look_edited) {
        ui.dwm_blur.Value(s.dwm_blur.empty() ? 4.0 : _wtof(s.dwm_blur.c_str()));
        const bool frost_on=s.dwm_frost!=L"off"; ui.dwm_frost_on.IsOn(frost_on);
        ui.dwm_frost.Value(!frost_on ? 15.0 : s.dwm_frost.empty() ? 15.0 : _wtof(s.dwm_frost.c_str()));
    }
    for(auto* t:{&ui.dwm_switch,&ui.title_switch,&ui.dwm_frost_on}) t->IsEnabled(ui.dwm_can);
    ui.dwm_blur.IsEnabled(ui.dwm_can);
    for(auto* b:{&ui.dwm_look_default,&ui.rule_add,&ui.dwm_clear_crash}) b->IsEnabled(ui.dwm_can);
    for(auto* c:{&ui.rule_kind,&ui.rule_by}) c->IsEnabled(ui.dwm_can);
    ui.rule_value.IsEnabled(ui.dwm_can);
    dwm_look_marks();
    // The rules: the list made again only when it changed. A Remove button holds its rule as text, not a control.
    if(ui.dwm_rules!=s.dwm_rules) {
        ui.dwm_rule_rows.Children().Clear(); ui.dwm_rules=s.dwm_rules;
        for(auto const& rule:s.dwm_rules) {
            wuxc::Grid row; row.MinHeight(40); row.ColumnSpacing(10);
            wuxc::ColumnDefinition left; left.Width(wux::GridLengthHelper::FromValueAndType(1,wux::GridUnitType::Star)); row.ColumnDefinitions().Append(left);
            wuxc::ColumnDefinition right; right.Width(wux::GridLengthHelper::Auto()); row.ColumnDefinitions().Append(right);
            wuxc::TextBlock text; text.Text(rule_words(rule)); text.VerticalAlignment(wux::VerticalAlignment::Center); text.TextWrapping(wux::TextWrapping::Wrap);
            wuxc::Button remove; wuxc::FontIcon icon; icon.Glyph(L"\xE74D"); icon.FontSize(14); icon.FontFamily(wux::Media::FontFamily(L"Segoe Fluent Icons, Segoe MDL2 Assets"));
            remove.Content(icon); remove.VerticalAlignment(wux::VerticalAlignment::Center); wuxc::Grid::SetColumn(remove,1);
            wux::Automation::AutomationProperties::SetName(remove,lg_text::rule_remove+rule);
            wuxc::ToolTipService::SetToolTip(remove,winrt::box_value(winrt::hstring(lg_text::rule_remove+rule)));
            remove.Click([rule](IInspectable const&,wux::RoutedEventArgs const&){ if(g_ui && g_ui->dwm_can) send(L"dwm remove "+rule); });
            row.Children().Append(text); row.Children().Append(remove); ui.dwm_rule_rows.Children().Append(row);
        }
    }
    for(auto const& child:ui.dwm_rule_rows.Children()) if(auto row=child.try_as<wuxc::Grid>()) for(auto const& c:row.Children()) if(auto b=c.try_as<wuxc::Button>()) b.IsEnabled(ui.dwm_can);
}

// ---- The Set up and About pages (S7)
static bool ticked(wuxc::CheckBox const& c) { const auto v=c.IsChecked(); return v && v.Value(); }
static void setup_marks() {
    auto& ui=*g_ui; View v; { std::lock_guard lock(g_view_lock); v=g_view; }
    const bool ready=g_pwsh_runs && g_package.found && windows_supported() && !v.state.consent && v.pending==0;
    ui.setup_go.IsEnabled(ready && ticked(ui.consent_diag) && ticked(ui.consent_capture) && ticked(ui.consent_background));
    const bool shell=ticked(ui.consent_shell) && !g_package.shell.empty();
    for(auto* c:{&ui.consent_flyouts,&ui.consent_banners,&ui.consent_jumplists}) c->IsEnabled(shell);
    ui.consent_shell.IsEnabled(!g_package.shell.empty()); ui.consent_dwm.IsEnabled(false); // the window glass part is not in this release (2026-12-23)
    ui.setup_shield.Visibility(ticked(ui.consent_dwm) ? wux::Visibility::Visible : wux::Visibility::Collapsed);
}
static void apply_setup(View const& v) {
    auto& ui=*g_ui; const auto& s=v.state;
    std::wstring checks=lg_text::setup_windows+std::to_wstring(g_windows_build)+(windows_supported() ? lg_text::setup_windows_ok : lg_text::setup_windows_bad);
    checks+=L"\n"+(g_pwsh_runs ? lg_text::setup_pwsh_ok+leaf_name(g_pwsh)
        : g_pwsh.empty() ? std::wstring(lg_text::setup_pwsh_missing) : std::wstring(lg_text::setup_pwsh_broken)+g_pwsh_check_detail);
    checks+=L"\n"+(g_package.found ? lg_text::setup_package+std::wstring(lg_text::app_version)+L"，"+leaf_name(g_root) : std::wstring(lg_text::setup_no_package));
    ui.setup_checks.Text(checks);
    ui.setup_pwsh_download.Visibility(g_pwsh_runs ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    ui.setup_note.Text(v.pending>0 && !s.consent ? std::wstring(lg_text::setup_working) : v.last_failure.rfind(L"setup",0)==0 ? lg_text::last_failed+v.last_failure : std::wstring());
    setup_marks();
    // The Set up page while nothing is set up; once it is, the list loses it and the Status page shows.
    ui.nav_setup.Visibility(s.consent ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    if(s.consent && !ui.was_set_up && ui.nav.SelectedIndex()==page_setup) ui.nav.SelectedIndex(page_status);
    ui.was_set_up=s.consent;
}
static void apply_about(View const& v) {
    auto& ui=*g_ui; const auto& s=v.state;
    ui.about_version.Text(lg_text::about_version+std::wstring(lg_text::app_version));
    std::wstring builds;
    if(!s.consent) builds=lg_text::about_not_set_up;
    else {
        builds=lg_text::about_taskbar+leaf_name(s.consent_runtime_dir);
        builds+=L"\n"+std::wstring(lg_text::about_shell)+(s.consent_shell_dir.empty() ? std::wstring(lg_text::about_none) : leaf_name(s.consent_shell_dir));
        builds+=L"\n"+std::wstring(lg_text::about_dwm);
    }
    builds+=L"\n"+std::wstring(lg_text::about_panel)+leaf_name(own_exe());
    ui.about_builds.Text(builds);
    const bool uninstall_ready=g_pwsh_runs && exists(g_root+L"\\uninstall.ps1") && v.pending==0;
    ui.uninstall_start.IsEnabled(uninstall_ready);
    ui.uninstall_yes.IsEnabled(uninstall_ready);
    if(ui.uninstall_note.Text()==lg_text::uninstalling) {} // stays while the uninstall script starts
    else if(!v.last_failure.empty() && v.last_failure.rfind(L"uninstall",0)==0)
        ui.uninstall_note.Text(lg_text::last_failed+v.last_failure);
    else if(v.pending==0) ui.uninstall_note.Text(L"");
}

// Release check: only started by the About page's button, never at startup or on a timer.
static std::vector<unsigned long> update_version_numbers(std::wstring s) {
    std::vector<unsigned long> parts;
    if(!s.empty() && (s[0]==L'v' || s[0]==L'V')) s.erase(0,1);
    size_t at=0;
    while(at<s.size() && parts.size()<4) {
        if(s[at]<L'0' || s[at]>L'9') break;
        unsigned long n=0;
        while(at<s.size() && s[at]>=L'0' && s[at]<=L'9') { n=n*10+static_cast<unsigned long>(s[at]-L'0'); ++at; }
        parts.push_back(n);
        if(at<s.size() && s[at]==L'.') ++at; else break;
    }
    return parts;
}
static bool update_version_newer(std::wstring const& remote,std::wstring const& local) {
    const auto a=update_version_numbers(remote), b=update_version_numbers(local);
    for(size_t i=0;i<4;++i) {
        const unsigned long x=i<a.size() ? a[i] : 0, y=i<b.size() ? b[i] : 0;
        if(x!=y) return x>y;
    }
    return false;
}
static UpdateCheckResult fetch_latest_release() {
    UpdateCheckResult result;
    struct Handle { HINTERNET h{}; ~Handle() { if(h) WinHttpCloseHandle(h); } };
    auto attempt=[&](bool direct) {
        Handle session, connection, request;
        const DWORD access=direct ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
        session.h=WinHttpOpen(L"GlassGlow/0.1.2",access,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
        if(!session.h && !direct) session.h=WinHttpOpen(L"GlassGlow/0.1.2",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
        if(!session.h) { result.detail=direct ? L"direct WinHttpOpen" : L"WinHttpOpen"; return false; }
        WinHttpSetTimeouts(session.h,5000,5000,10000,10000);
        connection.h=WinHttpConnect(session.h,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
        if(!connection.h) { result.detail=L"WinHttpConnect"; return false; }
        request.h=WinHttpOpenRequest(connection.h,L"GET",L"/repos/lider-a-s/GlassGlow/releases?per_page=1",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
        if(!request.h) { result.detail=L"WinHttpOpenRequest"; return false; }
        const wchar_t headers[]=L"User-Agent: GlassGlow/0.1.2\r\nAccept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
        if(!WinHttpAddRequestHeaders(request.h,headers,static_cast<DWORD>(-1),WINHTTP_ADDREQ_FLAG_ADD|WINHTTP_ADDREQ_FLAG_REPLACE)) { result.detail=L"WinHttpAddRequestHeaders"; return false; }
        if(!WinHttpSendRequest(request.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)) { result.detail=L"WinHttpSendRequest "+std::to_wstring(GetLastError()); return false; }
        if(!WinHttpReceiveResponse(request.h,nullptr)) { result.detail=L"WinHttpReceiveResponse "+std::to_wstring(GetLastError()); return false; }
        DWORD status=0, status_size=sizeof(status);
        if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&status_size,WINHTTP_NO_HEADER_INDEX)) { result.detail=L"WinHttpQueryHeaders"; return false; }
        if(status!=200) { result.detail=(direct ? L"direct HTTP " : L"HTTP ")+std::to_wstring(status); return false; }
        std::string body; DWORD available=0;
        for(;;) {
            if(!WinHttpQueryDataAvailable(request.h,&available)) { result.detail=L"WinHttpQueryDataAvailable"; return false; }
            if(available==0) break;
            if(available>1024*1024 || body.size()+available>2*1024*1024) { result.detail=L"response too large"; return false; }
            std::string chunk(size_t(available),'\0'); DWORD got=0;
            if(!WinHttpReadData(request.h,chunk.data(),available,&got)) { result.detail=L"WinHttpReadData"; return false; }
            if(got==0) break;
            body.append(chunk.data(),size_t(got));
        }
        json::JsonArray releases{nullptr};
        if(body.empty() || !json::JsonArray::TryParse(widen(body),releases) || !releases || releases.Size()==0) { result.detail=L"bad release list"; return false; }
        const auto first=releases.GetObjectAt(0);
        if(!first) { result.detail=L"bad release entry"; return false; }
        const std::wstring tag=jstr(first,L"tag_name");
        std::wstring url=jstr(first,L"html_url");
        if(tag.empty() || update_version_numbers(tag).empty()) { result.detail=L"no tag_name"; return false; }
        if(url.empty()) url=lg_text::update_page_url;
        result.latest=tag; result.url=url;
        result.status=update_version_newer(tag,lg_text::app_version) ? UpdateCheckResult::Status::available : UpdateCheckResult::Status::latest;
        result.detail.clear();
        return true;
    };
    if(attempt(false)) return result;
    const std::wstring proxy_detail=result.detail;
    result.detail.clear();
    if(attempt(true)) return result;
    result.detail=L"proxy "+proxy_detail+L"; "+result.detail;
    return result;
}
static void apply_update_result(UpdateCheckResult const& result) {
    g_update_busy=false;
    if(!g_ui) return;
    auto& ui=*g_ui;
    ui.about_check_update.IsEnabled(true);
    ui.about_update_note.Visibility(wux::Visibility::Visible);
    if(result.status==UpdateCheckResult::Status::latest) {
        g_update_url.clear(); ui.about_update_download.Visibility(wux::Visibility::Collapsed);
        ui.about_update_note.Text(lg_text::update_latest);
        log_line(L"update check: already latest "+result.latest);
    } else if(result.status==UpdateCheckResult::Status::available) {
        g_update_url=result.url; ui.about_update_download.Visibility(wux::Visibility::Visible);
        ui.about_update_note.Text(std::wstring(lg_text::update_available)+result.latest+lg_text::update_available_hint);
        log_line(L"update check: newer release "+result.latest);
    } else {
        g_update_url.clear(); ui.about_update_download.Visibility(wux::Visibility::Collapsed);
        ui.about_update_note.Text(lg_text::update_failed);
        log_line(L"update check: failed"+(result.detail.empty() ? std::wstring() : L" ("+result.detail+L")"));
    }
}
static void start_update_check(HWND hwnd) {
    if(g_update_busy.exchange(true)) return;
    g_update_url.clear();
    if(g_ui) {
        g_ui->about_check_update.IsEnabled(false);
        g_ui->about_update_download.Visibility(wux::Visibility::Collapsed);
        g_ui->about_update_note.Visibility(wux::Visibility::Visible);
        g_ui->about_update_note.Text(lg_text::update_checking);
    }
    log_line(L"update check: GET "+std::wstring(lg_text::update_api_url));
    std::thread([hwnd]{
        auto* result=new UpdateCheckResult(fetch_latest_release());
        if(!PostMessageW(hwnd,msg_update,0,reinterpret_cast<LPARAM>(result))) delete result;
    }).detach();
}

// The state into the controls. Events raised while this runs are ignored (updating).
static void apply_view() {
    auto& ui=*g_ui; View v; { std::lock_guard lock(g_view_lock); v=g_view; }
    const auto& s=v.state; ui.updating=true; ui.keeper_alive=s.keeper_alive;
    // The headline.
    wchar_t const* head=lg_text::state_off; winrt::Windows::UI::Color dot{255,138,138,138};
    switch(s.icon) {
    case IconState::on: head=lg_text::state_on; dot={255,59,165,92}; break;
    case IconState::starting: head=lg_text::state_starting; dot={255,227,179,65}; break;
    case IconState::paused: head=lg_text::state_paused; break;
    case IconState::attention: head=lg_text::state_attention; dot={255,240,163,10}; break;
    default: head=s.consent ? lg_text::state_off : lg_text::state_not_set_up; break;
    }
    if(ui.high_contrast) dot=sys_color(COLOR_WINDOWTEXT); // colour is not the only sign: the headline says it
    ui.state_text.Text(head); ui.state_dot.Foreground(wux::Media::SolidColorBrush(dot));
    std::wstring note=s.tip; const std::wstring prefix=std::wstring(lg_text::app)+L"："; if(note.rfind(prefix,0)==0) note=note.substr(prefix.size());
    if(!note.empty()) note[0]=wchar_t(towupper(note[0]));
    if(!s.note.empty()) note+=L". "+std::wstring(1,wchar_t(towupper(s.note[0])))+s.note.substr(1);
    // The headline says it already when all is well: the note is only for something more.
    if(s.icon==IconState::on && s.note.empty()) note.clear();
    ui.state_note.Text(note.empty() ? std::wstring() : note+L".");
    ui.state_note.Visibility(note.empty() ? wux::Visibility::Collapsed : wux::Visibility::Visible); // no empty line (S8)
    ui.retry.IsEnabled(s.live);
    // The values of the controls: left as they were set while a change sent from here is on its way.
    const bool hold=v.pending>0 || GetTickCount64()<g_hold_until;
    if(!hold) ui.master_switch.IsOn(s.keeper_alive && s.enabled);
    ui.master_switch.IsEnabled(s.consent && v.pending==0);
    if(!hold) ui.side_startup.IsOn(s.shortcut);
    ui.side_startup.IsEnabled(s.consent && g_pwsh_runs && v.pending==0);
    auto host_phase=[&](wchar_t const* name)->std::wstring {
        for(auto const& [n,phase]:s.shell_hosts) if(n==name) return phase;
        return {};
    };
    auto host_state=[&](wchar_t const* name,wchar_t const*& note)->bool {
        const auto phase=host_phase(name);
        if(phase==L"running") { note=lg_text::comp_running; return true; }
        if(phase==L"starting") { note=lg_text::state_starting; return false; }
        if(phase==L"native" || phase==L"fallback") { note=lg_text::comp_native; return false; }
        if(phase.empty()) { note=s.keeper_alive ? lg_text::comp_not_started : lg_text::comp_stopped; return false; }
        note=lg_text::comp_stopping; return false;
    };
    const bool taskbar_on=s.keeper_alive && s.phase==L"session";
    ui.comp_taskbar.IsOn(taskbar_on);
    ui.comp_taskbar_note.Text(taskbar_on ? lg_text::comp_running : s.consent ? (s.keeper_alive ? lg_text::state_starting : lg_text::comp_stopped) : lg_text::comp_not_started);
    wchar_t const* note_notifications=lg_text::comp_not_started;
    const bool notifications_on=host_state(L"notifications",note_notifications);
    ui.comp_notifications.IsOn(notifications_on); ui.comp_notifications_note.Text(note_notifications);
    wchar_t const* note_start=lg_text::comp_not_started;
    const bool start_on=host_state(L"start",note_start);
    ui.comp_start.IsOn(start_on); ui.comp_start_note.Text(note_start);
    ui.busy.Text(v.pending>0 ? std::wstring(lg_text::working) : v.last_failure.empty() ? std::wstring() : lg_text::last_failed+v.last_failure);
    ui.busy.Visibility(ui.busy.Text().empty() ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    // The cards.
    const auto sections=status_sections(s);
    for(size_t i=0;i<sections.size() && i<ui.card_bodies.size();++i) ui.card_bodies[i].Text(sections[i].second);
    // The surfaces.
    const bool can=s.consent && !s.session_host().empty();
    for(unsigned f=0;f<lg_surfaces::family_count && f<ui.switches.size();++f) {
        const auto b=lg_surfaces::bit(f);
        if(!hold) ui.switches[f].IsOn(!(s.surfaces_off&b));
        ui.switches[f].IsEnabled(can);
        const std::wstring mark=(s.faulted&b) ? lg_text::mark_faulted : (s.refused&b) ? lg_text::mark_refused : L"";
        ui.switch_notes[f].Text(mark); ui.switch_notes[f].Visibility(mark.empty() ? wux::Visibility::Collapsed : wux::Visibility::Visible);
    }
    const auto ew=lg_surfaces::bit(lg_surfaces::explorer_windows);
    if(!hold) ui.explorer_mode.SelectedIndex((s.surfaces_fake&ew) ? 1 : 0);
    ui.explorer_mode.IsEnabled(can && !(s.surfaces_off&ew));
    const bool shell_can=s.consent && !s.consent_shell_dir.empty() && !g_pwsh.empty() && v.pending==0;
    if(ui.shell_search) {
        if(!hold) { ui.shell_search.IsOn(s.shell_search); ui.shell_banners.IsOn(s.shell_banners); ui.shell_jumplists.IsOn(s.shell_jumplists); }
        ui.shell_search.IsEnabled(shell_can); ui.shell_banners.IsEnabled(shell_can); ui.shell_jumplists.IsEnabled(shell_can);
    }
    // The profiles: the list made again only when it changed.
    bool same=ui.profiles.size()==v.profiles.size();
    for(size_t i=0;same && i<v.profiles.size();++i) same=ui.profiles[i].name==v.profiles[i].name && ui.profiles[i].active==v.profiles[i].active && ui.profiles[i].modified==v.profiles[i].modified;
    // Not while its list is open (S9): a list made again under the pointer loses the item being picked. It is made
    // again at the next update once the list has closed.
    if(!same && !ui.profile_box.IsDropDownOpen()) {
        const int keep=ui.profile_box.SelectedIndex(); const bool had=!ui.profiles.empty();
        ui.profile_box.Items().Clear(); int active=-1;
        for(size_t i=0;i<v.profiles.size();++i) {
            ui.profile_box.Items().Append(winrt::box_value(winrt::hstring(v.profiles[i].name+(v.profiles[i].modified ? lg_text::modified : L""))));
            if(v.profiles[i].active) active=int(i);
        }
        ui.profiles=v.profiles; ui.profile_box.SelectedIndex(had && keep>=0 && keep<int(v.profiles.size()) ? keep : active);
    }
    for(auto* c:{&ui.profile_box}) c->IsEnabled(can);
    for(auto* b:{&ui.use,&ui.del,&ui.save,&ui.rename}) b->IsEnabled(can);
    // Behaviour.
    auto index=[](std::wstring const& value,std::initializer_list<wchar_t const*> options){ int i=0; for(auto o:options) { if(value==o) return i; ++i; } return -1; };
    if(!hold) {
        ui.backdrop.SelectedIndex(index(s.backdrop,{L"auto",L"live",L"still"})); ui.recording.IsOn(s.recording);
        ui.theme.SelectedIndex(index(s.theme,{L"system",L"dark",L"light"}));
        ui.quality.SelectedIndex(index(s.quality,{L"visual-first",L"power-saver",L"custom"})); ui.battery.IsOn(s.battery_saver);
    }
    for(auto* c:{&ui.backdrop,&ui.theme,&ui.quality}) c->IsEnabled(can);
    for(auto* t:{&ui.recording,&ui.battery}) t->IsEnabled(can);
    ui.fps_note.Text(s.consent ? lg_text::fps_note_set_up+std::to_wstring(s.consent_fps)+lg_text::fps_note_caps : std::wstring());
    // The Look page: the rows take the state's values unless a change made here is still on its way.
    ui.can=can; ui.custom_quality=s.quality==L"custom";
    const bool look_hold=!g_look_dirty.empty() || GetTickCount64()<g_look_hold_until || v.pending>0;
    if(!look_hold) for(auto& r:ui.look_rows) { r.value=lg_look::keys[r.key].get(s.style); show_row(r); }
    look_marks();
    std::wstring active; bool modified=false; for(auto const& p:v.profiles) if(p.active) { active=p.name; modified=p.modified; }
    ui.look_profile.Text(active.empty() ? std::wstring(lg_text::look_no_profile) : lg_text::look_profile_in_use+active+(modified ? lg_text::modified : L""));
    for(auto* b:{&ui.look_round,&ui.look_classic,&ui.look_defaults,&ui.look_save}) b->IsEnabled(can);
    apply_dwm(v); apply_setup(v); apply_about(v);
    ui.updating=false;
}

// The parts made in code: the Status page's cards and a row per surface.
static void build_parts() {
    auto& ui=*g_ui;
    const auto card_style=ui.root.Resources().Lookup(winrt::box_value(L"LgCardBorder")).as<wux::Style>();
    const auto title_style=ui.root.Resources().Lookup(winrt::box_value(L"LgCardTitle")).as<wux::Style>();
    State now; { std::lock_guard lock(g_view_lock); now=g_view.state; }
    for(auto const& [title,body]:status_sections(now)) {
        wuxc::Border card; card.Style(card_style); wuxc::StackPanel panel;
        wuxc::TextBlock head; head.Text(title); head.Style(title_style);
        wuxc::TextBlock text; text.TextWrapping(wux::TextWrapping::Wrap); text.IsTextSelectionEnabled(true);
        panel.Children().Append(head); panel.Children().Append(text); card.Child(panel);
        ui.cards.Children().Append(card); ui.card_bodies.push_back(text);
    }
    for(unsigned f=0;f<lg_surfaces::family_count;++f) {
        wuxc::Grid row; row.MinHeight(44);
        wuxc::ColumnDefinition left; left.Width(wux::GridLengthHelper::FromValueAndType(1,wux::GridUnitType::Star)); row.ColumnDefinitions().Append(left);
        wuxc::ColumnDefinition right; right.Width(wux::GridLengthHelper::Auto()); row.ColumnDefinitions().Append(right);
        wuxc::StackPanel names; names.VerticalAlignment(wux::VerticalAlignment::Center);
        wuxc::TextBlock name; name.Text(lg_text::surface_names[f]);
        wuxc::TextBlock note; note.FontSize(12); note.Opacity(0.75); note.TextWrapping(wux::TextWrapping::Wrap); note.Visibility(wux::Visibility::Collapsed);
        names.Children().Append(name); names.Children().Append(note);
        wuxc::ToggleSwitch toggle; toggle.OnContent(winrt::box_value(winrt::hstring())); toggle.OffContent(winrt::box_value(winrt::hstring())); toggle.MinWidth(0);
        toggle.HorizontalAlignment(wux::HorizontalAlignment::Right); toggle.VerticalAlignment(wux::VerticalAlignment::Center);
        wux::Automation::AutomationProperties::SetName(toggle,lg_text::surface_names[f]);
        wuxc::Grid::SetColumn(toggle,1);
        row.Children().Append(names); row.Children().Append(toggle);
        ui.surface_rows.Children().Append(row); ui.switches.push_back(toggle); ui.switch_notes.push_back(note);
        const std::wstring key=lg_surfaces::keys[f];
        // The control comes from the event's sender: a handler that held it would keep the page alive after closing.
        toggle.Toggled([key](IInspectable const& sender,wux::RoutedEventArgs const&){
            if(!g_ui || g_ui->updating) return;
            const bool fake=key==L"explorer_windows" && g_ui->explorer_mode.SelectedIndex()==1;
            send(L"surface "+key+L" "+(sender.as<wuxc::ToggleSwitch>().IsOn() ? (fake ? L"fake" : L"on") : L"off"));
        });
    }
    ui.updating=true; build_look(); ui.updating=false;
}

static std::wstring selected_profile() {
    const int i=g_ui->profile_box.SelectedIndex();
    return i>=0 && i<int(g_ui->profiles.size()) ? g_ui->profiles[size_t(i)].name : std::wstring();
}
static bool selected_builtin() {
    const int i=g_ui->profile_box.SelectedIndex();
    return i>=0 && i<int(g_ui->profiles.size()) && g_ui->profiles[size_t(i)].builtin;
}
static void wire() {
    auto& ui=*g_ui;
    ui.nav.SelectionChanged([](IInspectable const&,wuxc::SelectionChangedEventArgs const&){ show_page(g_ui->nav.SelectedIndex()); });
    ui.master_switch.Toggled([](IInspectable const& sender,wux::RoutedEventArgs const&){
        if(!g_ui || g_ui->updating) return;
        send(sender.as<wuxc::ToggleSwitch>().IsOn() ? L"resume" : L"pause");
    });
    ui.side_startup.Toggled([](IInspectable const& sender,wux::RoutedEventArgs const&){
        if(!g_ui || g_ui->updating) return;
        send(sender.as<wuxc::ToggleSwitch>().IsOn() ? L"signin on" : L"signin off");
    });
    ui.preset_clear.Click([](auto&&,auto&&){ look_preset(0); });
    ui.preset_balanced.Click([](auto&&,auto&&){ look_preset(1); });
    ui.preset_sharp.Click([](auto&&,auto&&){ look_preset(2); });
    ui.retry.Click([](auto&&,auto&&){ send(L"retry"); });
    ui.logs.Click([](auto&&,auto&&){ send(L"logs"); });
    ui.dumps.Click([](auto&&,auto&&){ send(L"dumps"); });
    ui.report.Click([](auto&&,auto&&){ send(L"report"); g_ui->busy.Text(lg_text::report_copied); });
    ui.explorer_mode.SelectionChanged([](IInspectable const&,wuxc::SelectionChangedEventArgs const&){
        if(g_ui->updating) return;
        const auto ew=size_t(lg_surfaces::explorer_windows);
        if(ew<g_ui->switches.size() && g_ui->switches[ew].IsOn()) send(std::wstring(L"surface explorer_windows ")+(g_ui->explorer_mode.SelectedIndex()==1 ? L"fake" : L"on"));
    });
    for(auto [toggle,key]:{std::pair<wuxc::ToggleSwitch*,wchar_t const*>{&ui.shell_search,L"search"},std::pair<wuxc::ToggleSwitch*,wchar_t const*>{&ui.shell_banners,L"banners"},std::pair<wuxc::ToggleSwitch*,wchar_t const*>{&ui.shell_jumplists,L"jumplists"}})
        toggle->Toggled([key](IInspectable const& sender,wux::RoutedEventArgs const&){
            if(!g_ui || g_ui->updating) return;
            send(std::wstring(L"shell-target ")+key+(sender.as<wuxc::ToggleSwitch>().IsOn() ? L" on" : L" off"));
        });
    auto choice=[](wuxc::ComboBox const& box,wchar_t const* key,std::vector<std::wstring> values){
        box.SelectionChanged([key,values](IInspectable const& sender,wuxc::SelectionChangedEventArgs const&){
            if(!g_ui || g_ui->updating) return; const int i=sender.as<wuxc::ComboBox>().SelectedIndex();
            if(i>=0 && i<int(values.size())) send(std::wstring(L"style ")+key+L"="+values[size_t(i)]);
        });
    };
    choice(ui.backdrop,L"backdrop",{L"auto",L"live",L"still"});
    choice(ui.theme,L"theme",{L"system",L"dark",L"light"});
    choice(ui.quality,L"quality",{L"visual-first",L"power-saver",L"custom"});
    ui.recording.Toggled([](auto&&,auto&&){ if(!g_ui->updating) send(std::wstring(L"style backdrop_recording=")+(g_ui->recording.IsOn() ? L"on" : L"off")); });
    ui.battery.Toggled([](auto&&,auto&&){ if(!g_ui->updating) send(std::wstring(L"style battery_saver=")+(g_ui->battery.IsOn() ? L"on" : L"off")); });
    // Profiles: the names are checked here as the session host checks them, so a refused one says why at once.
    auto hint=[](std::wstring const& text){ g_ui->profile_hint.Text(text); };
    ui.profile_box.SelectionChanged([hint](IInspectable const&,wuxc::SelectionChangedEventArgs const&){ hint(selected_builtin() ? lg_text::profile_builtin : L""); });
    ui.use.Click([](auto&&,auto&&){ const auto n=selected_profile(); if(!n.empty()) send(L"profile "+n); });
    ui.del.Click([hint](auto&&,auto&&){ const auto n=selected_profile(); if(n.empty()) return; if(selected_builtin()) { hint(lg_text::profile_builtin); return; } send(L"profile-delete "+n); });
    ui.save.Click([hint](auto&&,auto&&){
        const std::wstring n(g_ui->profile_name.Text()); if(!valid_name(n)) { hint(lg_text::profile_name_bad); return; }
        hint(L""); send(L"profile-save "+n);
    });
    ui.rename.Click([hint](auto&&,auto&&){
        const auto from=selected_profile(); const std::wstring to(g_ui->profile_name.Text());
        if(from.empty()) return; if(selected_builtin()) { hint(lg_text::profile_builtin); return; }
        if(!valid_name(to)) { hint(lg_text::profile_name_bad); return; }
        hint(L""); send(L"profile-rename "+from+L" "+to);
    });
    // The Look page's buttons.
    ui.look_round.Click([](auto&&,auto&&){
        if(auto* r=look_row(L"radius")) look_set(*r,lg_style::GlassStyle{}.radius,false);
        if(auto* r=look_row(L"hover_drop")) look_set(*r,1,false);
        look_send_soon(); look_marks();
    });
    ui.look_classic.Click([](auto&&,auto&&){
        if(auto* r=look_row(L"radius")) look_set(*r,8,false);
        if(auto* r=look_row(L"hover_drop")) look_set(*r,2,false);
        look_send_soon(); look_marks();
    });
    ui.look_revert.Click([](auto&&,auto&&){ if(g_look_snapshot) look_set_all(g_look_opened,false); });
    ui.look_defaults.Click([](auto&&,auto&&){ look_set_all(lg_style::GlassStyle{},true); });
    ui.look_save.Click([](auto&&,auto&&){
        const std::wstring n(g_ui->look_name.Text());
        if(!valid_name(n)) { g_ui->look_note.Text(lg_text::profile_name_bad); return; }
        bool builtin=false; for(auto const& p:g_ui->profiles) if(p.builtin && _wcsicmp(p.name.c_str(),n.c_str())==0) builtin=true;
        if(builtin || _wcsicmp(n.c_str(),L"default")==0) { g_ui->look_note.Text(lg_text::profile_builtin); return; }
        g_ui->look_note.Text(lg_text::look_saved+n); send(L"profile-save "+n);
    });
    // The Set up page: the button waits for the three consents the taskbar glass needs; the choices go as one command.
    for(auto* c:{&ui.consent_diag,&ui.consent_capture,&ui.consent_background,&ui.consent_shell,&ui.consent_flyouts,&ui.consent_banners,&ui.consent_jumplists,&ui.consent_dwm}) {
        c->Checked([](auto&&,auto&&){ if(g_ui) setup_marks(); }); c->Unchecked([](auto&&,auto&&){ if(g_ui) setup_marks(); });
    }
    ui.setup_fps.SelectedIndex(1);
    ui.setup_disclosure.Click([](auto&&,auto&&){ send(L"disclosure"); });
    ui.setup_pwsh_download.Click([](auto&&,auto&&){
        log_line(L"setup: opening PowerShell 7 download page");
        ShellExecuteW(nullptr,L"open",lg_text::setup_pwsh_download_url,nullptr,nullptr,SW_SHOWNORMAL);
    });
    ui.setup_go.Click([](auto&&,auto&&){
        auto& ui=*g_ui; if(!ticked(ui.consent_diag) || !ticked(ui.consent_capture) || !ticked(ui.consent_background)) return;
        static wchar_t const* const rates[]{L"30",L"60",L"120",L"144",L"240"};
        const int i=std::clamp(ui.setup_fps.SelectedIndex(),0,4);
        auto bit=[](wuxc::CheckBox const& c){ return ticked(c) && c.IsEnabled() ? L"1" : L"0"; };
        const bool shell=ticked(ui.consent_shell) && ui.consent_shell.IsEnabled();
        send(std::wstring(L"setup fps=")+rates[i]+L" shell="+(shell ? L"1" : L"0")+L" flyouts="+(shell ? bit(ui.consent_flyouts) : L"0")
            +L" banners="+(shell ? bit(ui.consent_banners) : L"0")+L" jumplists="+(shell ? bit(ui.consent_jumplists) : L"0")+L" dwm="+bit(ui.consent_dwm));
        ui.setup_note.Text(lg_text::setup_working);
    });
    // The About page; Uninstall asks once more on the page itself.
    ui.about_disclosure.Click([](auto&&,auto&&){ send(L"disclosure"); });
    ui.about_folder.Click([](auto&&,auto&&){ send(L"folder"); });
    ui.about_github.Click([](auto&&,auto&&){ send(L"github"); });
    ui.about_check_update.Click([](auto&&,auto&&){ start_update_check(g_hwnd); });
    ui.about_update_download.Click([](auto&&,auto&&){ if(!g_update_url.empty()) ShellExecuteW(nullptr,L"open",g_update_url.c_str(),nullptr,nullptr,SW_SHOWNORMAL); });
    ui.uninstall_start.Click([](auto&&,auto&&){ g_ui->uninstall_confirm.Visibility(wux::Visibility::Visible); });
    ui.uninstall_no.Click([](auto&&,auto&&){ g_ui->uninstall_confirm.Visibility(wux::Visibility::Collapsed); });
    ui.uninstall_yes.Click([](auto&&,auto&&){ g_ui->uninstall_confirm.Visibility(wux::Visibility::Collapsed); g_ui->uninstall_note.Text(lg_text::uninstalling); send(L"uninstall"); });
    // The DWM page.
    ui.dwm_refresh.Click([](auto&&,auto&&){ refresh(); read_dwm_details(); });
    ui.dwm_switch.Toggled([](IInspectable const& sender,wux::RoutedEventArgs const&){
        if(!g_ui || g_ui->updating) return; send(std::wstring(L"dwm ")+(sender.as<wuxc::ToggleSwitch>().IsOn() ? L"on" : L"off")); });
    ui.title_switch.Toggled([](IInspectable const& sender,wux::RoutedEventArgs const&){
        if(!g_ui || g_ui->updating) return; send(std::wstring(L"dwm title_bars=")+(sender.as<wuxc::ToggleSwitch>().IsOn() ? L"on" : L"off")); });
    auto look_moved=[](){ if(!g_ui || g_ui->updating) return; g_dwm_look_edited=true; dwm_look_marks(); };
    ui.dwm_blur.ValueChanged([look_moved](IInspectable const&,wuxc::Primitives::RangeBaseValueChangedEventArgs const&){ look_moved(); });
    ui.dwm_frost.ValueChanged([look_moved](IInspectable const&,wuxc::Primitives::RangeBaseValueChangedEventArgs const&){ look_moved(); });
    ui.dwm_frost_on.Toggled([look_moved](IInspectable const&,wux::RoutedEventArgs const&){ look_moved(); });
    ui.dwm_apply.Click([](auto&&,auto&&){ g_dwm_look_edited=false; send(L"dwm "+dwm_look_args()); });
    ui.dwm_look_default.Click([](auto&&,auto&&){ g_dwm_look_edited=false; send(L"dwm look default"); });
    ui.rule_kind.SelectedIndex(0); ui.rule_by.SelectedIndex(0);
    ui.rule_add.Click([](auto&&,auto&&){
        const std::wstring value(g_ui->rule_value.Text());
        if(!rule_value_ok(value)) { g_ui->rule_hint.Text(lg_text::rule_bad); return; }
        static wchar_t const* const kinds[]{L"exe",L"class",L"package"};
        const int by=std::clamp(g_ui->rule_by.SelectedIndex(),0,2);
        g_ui->rule_hint.Text(L""); send(std::wstring(L"dwm ")+(g_ui->rule_kind.SelectedIndex()==1 ? L"take " : L"except ")+kinds[by]+L"="+value);
        g_ui->rule_value.Text(L"");
    });
    ui.dwm_clear_crash.Click([](auto&&,auto&&){ send(L"dwm clear-crash"); });
    // Tab past the last control comes round to the first (and Shift+Tab to the last), inside the window.
    ui.source.TakeFocusRequested([](wux::Hosting::DesktopWindowXamlSource const& source,wux::Hosting::DesktopWindowXamlSourceTakeFocusRequestedEventArgs const& args){
        using R=wux::Hosting::XamlSourceFocusNavigationReason; const auto why=args.Request().Reason();
        const auto next=why==R::Last || why==R::Up || why==R::Left ? R::Last : R::First;
        source.NavigateFocus(wux::Hosting::XamlSourceFocusNavigationRequest(next));
    });
}

static void place_island() { RECT r{}; GetClientRect(g_hwnd,&r); if(g_ui && g_ui->island) SetWindowPos(g_ui->island,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_SHOWWINDOW|SWP_NOZORDER|SWP_NOACTIVATE); }

static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM w,LPARAM l) {
    switch(message) {
    case WM_SIZE: place_island(); return 0;
    case WM_DPICHANGED: { auto const* r=reinterpret_cast<RECT const*>(l); SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE); return 0; }
    case WM_GETMINMAXINFO: { auto* mm=reinterpret_cast<MINMAXINFO*>(l); const UINT dpi=GetDpiForWindow(window); mm->ptMinTrackSize={MulDiv(760,int(dpi),96),MulDiv(480,int(dpi),96)}; return 0; }
    case WM_TIMER: if(w==timer_look) { look_flush(); return 0; } break;
    case WM_SETTINGCHANGE:
        if(g_ui && ((l && std::wstring_view(reinterpret_cast<wchar_t const*>(l))==L"ImmersiveColorSet") || w==SPI_SETHIGHCONTRAST)) { apply_theme(); apply_view(); }
        break;
    case WM_SETFOCUS: if(g_ui && g_ui->island) SetFocus(g_ui->island); return 0;
    case msg_view: if(g_ui) apply_view(); return 0;
    case msg_update: {
        const std::unique_ptr<UpdateCheckResult> result(reinterpret_cast<UpdateCheckResult*>(l));
        if(g_ui && result) apply_update_result(*result);
        return 0;
    }
    case WM_COPYDATA: {
        // From the tray: "PENDING<tab>LAST FAILURE<tab>THE LAST DWM CHANGE'S WORDS".
        auto const* data=reinterpret_cast<COPYDATASTRUCT const*>(l);
        if(data && data->dwData==0x4C48 && data->cbData<=16384) {
            const std::wstring text(static_cast<wchar_t const*>(data->lpData),data->cbData/sizeof(wchar_t));
            const auto tab=text.find(L'\t'); const auto tab2=tab==std::wstring::npos ? tab : text.find(L'\t',tab+1);
            const int before=g_remote_pending;
            g_remote_pending=_wtoi(text.c_str());
            g_remote_failure=tab==std::wstring::npos ? std::wstring() : text.substr(tab+1,tab2==std::wstring::npos ? std::wstring::npos : tab2-tab-1);
            g_remote_dwm=tab2==std::wstring::npos ? std::wstring() : text.substr(tab2+1);
            if(before>0 && g_remote_pending==0) { g_hold_until=0; refresh(); read_profiles(); if(g_dwm_seen) read_dwm_details(); } // read the state the change made at once
            publish_view();
        }
        return TRUE;
    }
    // Closing the panel's window only puts the panel away (2026-12-23): the tray process and its icon stay, and
    // "open" from the icon brings the window back. Quitting is the tray menu's "退出玻光" alone.
    case WM_CLOSE: log_line(L"panel window closed: the tray and its icon stay"); look_flush(); DestroyWindow(window); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window,message,w,l);
}

static int window_main() {
    const ULONGLONG begun=GetTickCount64(); g_opened_at=begun;
    const HINSTANCE instance=GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{}; wc.cbSize=sizeof(wc); wc.lpfnWndProc=window_proc; wc.hInstance=instance; wc.lpszClassName=L"LiquidGlassPanelWindow";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); RegisterClassExW(&wc); // already registered at a second opening: harmless
    const UINT dpi=GetDpiForSystem(); RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    const int w=std::min(MulDiv(920,int(dpi),96),int(work.right-work.left)), h=std::min(MulDiv(720,int(dpi),96),int(work.bottom-work.top));
    const HWND window=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP,wc.lpszClassName,lg_text::app,WS_OVERLAPPEDWINDOW,
        work.left+(work.right-work.left-w)/2,work.top+(work.bottom-work.top-h)/2,w,h,nullptr,nullptr,instance,nullptr);
    if(!window) { log_line(L"window: not made"); return 1; }
    ChangeWindowMessageFilterEx(window,WM_COPYDATA,MSGFLT_ALLOW,nullptr);
    g_hwnd=window;
    Ui ui; g_ui=&ui;
    try {
        ui.manager=wux::Hosting::WindowsXamlManager::InitializeForCurrentThread();
        ui.source=wux::Hosting::DesktopWindowXamlSource();
        ui.native=ui.source.as<IDesktopWindowXamlSourceNative2>();
        winrt::check_hresult(ui.native->AttachToWindow(window));
        winrt::check_hresult(ui.native->get_WindowHandle(&ui.island));
        ui.root=wux::Markup::XamlReader::Load(page_xaml()).as<wux::FrameworkElement>();
        ui.nav=named<wuxc::ListView>(L"Nav"); ui.page_status=named<wuxc::StackPanel>(L"PageStatus"); ui.page_surfaces=named<wuxc::StackPanel>(L"PageSurfaces");
        ui.cards=named<wuxc::StackPanel>(L"Cards"); ui.surface_rows=named<wuxc::StackPanel>(L"SurfaceRows");
        ui.state_dot=named<wuxc::TextBlock>(L"StateDot"); ui.state_text=named<wuxc::TextBlock>(L"StateText"); ui.state_note=named<wuxc::TextBlock>(L"StateNote");
        ui.busy=named<wuxc::TextBlock>(L"BusyText"); ui.profile_hint=named<wuxc::TextBlock>(L"ProfileHint"); ui.fps_note=named<wuxc::TextBlock>(L"FpsNote");
        ui.brand_icon=named<wuxc::Image>(L"BrandIcon");
        ui.side_startup=named<wuxc::ToggleSwitch>(L"SideStartup");
    ui.master_switch=named<wuxc::ToggleSwitch>(L"MasterSwitch");
        ui.comp_taskbar=named<wuxc::ToggleSwitch>(L"CompTaskbar"); ui.comp_notifications=named<wuxc::ToggleSwitch>(L"CompNotifications"); ui.comp_start=named<wuxc::ToggleSwitch>(L"CompStart");
        ui.comp_taskbar_note=named<wuxc::TextBlock>(L"CompTaskbarNote"); ui.comp_notifications_note=named<wuxc::TextBlock>(L"CompNotificationsNote"); ui.comp_start_note=named<wuxc::TextBlock>(L"CompStartNote");
        ui.retry=named<wuxc::Button>(L"RetryButton"); ui.logs=named<wuxc::Button>(L"LogsButton");
        ui.dumps=named<wuxc::Button>(L"DumpsButton"); ui.report=named<wuxc::Button>(L"ReportButton");
        ui.use=named<wuxc::Button>(L"ProfileUse"); ui.del=named<wuxc::Button>(L"ProfileDelete"); ui.save=named<wuxc::Button>(L"ProfileSave"); ui.rename=named<wuxc::Button>(L"ProfileRename");
        ui.explorer_mode=named<wuxc::ComboBox>(L"ExplorerMode"); ui.profile_box=named<wuxc::ComboBox>(L"ProfileBox");
        ui.shell_search=named<wuxc::ToggleSwitch>(L"ShellSearch"); ui.shell_banners=named<wuxc::ToggleSwitch>(L"ShellBanners"); ui.shell_jumplists=named<wuxc::ToggleSwitch>(L"ShellJumplists");
        ui.backdrop=named<wuxc::ComboBox>(L"BackdropBox"); ui.theme=named<wuxc::ComboBox>(L"ThemeBox"); ui.quality=named<wuxc::ComboBox>(L"QualityBox");
        ui.recording=named<wuxc::ToggleSwitch>(L"RecordingSwitch"); ui.battery=named<wuxc::ToggleSwitch>(L"BatterySwitch");
        ui.profile_name=named<wuxc::TextBox>(L"ProfileName");
        ui.page_look=named<wuxc::Grid>(L"PageLook"); ui.look_fixed=named<wuxc::StackPanel>(L"LookFixed"); ui.look_groups=named<wuxc::StackPanel>(L"LookGroups");
        ui.look_quick=named<wuxc::StackPanel>(L"LookQuick"); ui.preset_note=named<wuxc::TextBlock>(L"PresetNote");
        ui.preset_clear=named<wuxc::Button>(L"PresetClear"); ui.preset_balanced=named<wuxc::Button>(L"PresetBalanced"); ui.preset_sharp=named<wuxc::Button>(L"PresetSharp");
        ui.look_profile=named<wuxc::TextBlock>(L"LookProfile"); ui.look_note=named<wuxc::TextBlock>(L"LookNote");
        ui.look_round=named<wuxc::Button>(L"LookRound"); ui.look_classic=named<wuxc::Button>(L"LookClassic");
        ui.look_revert=named<wuxc::Button>(L"LookRevert"); ui.look_defaults=named<wuxc::Button>(L"LookDefaults");
        ui.look_save=named<wuxc::Button>(L"LookSave"); ui.look_name=named<wuxc::TextBox>(L"LookName");
        ui.page_dwm=named<wuxc::StackPanel>(L"PageDwm"); ui.dwm_controls=named<wuxc::StackPanel>(L"DwmControls"); ui.dwm_rule_rows=named<wuxc::StackPanel>(L"DwmRuleRows");
        ui.advanced_auto_hide=named<wuxc::StackPanel>(L"AdvancedAutoHide");
        ui.dwm_missing=named<wux::FrameworkElement>(L"DwmMissing"); ui.dwm_state=named<wuxc::TextBlock>(L"DwmState"); ui.dwm_result=named<wuxc::TextBlock>(L"DwmResult");
        ui.dwm_details=named<wuxc::TextBlock>(L"DwmDetails"); ui.dwm_blur_value=named<wuxc::TextBlock>(L"DwmBlurValue"); ui.dwm_frost_value=named<wuxc::TextBlock>(L"DwmFrostValue");
        ui.rule_hint=named<wuxc::TextBlock>(L"RuleHint"); ui.dwm_switch=named<wuxc::ToggleSwitch>(L"DwmSwitch"); ui.title_switch=named<wuxc::ToggleSwitch>(L"TitleSwitch");
        ui.dwm_frost_on=named<wuxc::ToggleSwitch>(L"DwmFrostOn"); ui.dwm_blur=named<wuxc::Slider>(L"DwmBlur"); ui.dwm_frost=named<wuxc::Slider>(L"DwmFrost");
        ui.dwm_refresh=named<wuxc::Button>(L"DwmRefresh"); ui.dwm_apply=named<wuxc::Button>(L"DwmApply"); ui.dwm_look_default=named<wuxc::Button>(L"DwmLookDefault");
        ui.rule_add=named<wuxc::Button>(L"RuleAdd"); ui.dwm_clear_crash=named<wuxc::Button>(L"DwmClearCrash");
        ui.rule_kind=named<wuxc::ComboBox>(L"RuleKind"); ui.rule_by=named<wuxc::ComboBox>(L"RuleBy"); ui.rule_value=named<wuxc::TextBox>(L"RuleValue");
        for(int i=0;i<6;++i) ui.pills.push_back(named<wux::FrameworkElement>((L"Pill"+std::to_wstring(i)).c_str()));
        ui.page_setup=named<wuxc::StackPanel>(L"PageSetup"); ui.page_about=named<wuxc::StackPanel>(L"PageAbout"); ui.uninstall_confirm=named<wuxc::StackPanel>(L"UninstallConfirm");
        ui.nav_setup=named<wuxc::ListViewItem>(L"NavSetup"); ui.setup_checks=named<wuxc::TextBlock>(L"SetupChecks"); ui.setup_note=named<wuxc::TextBlock>(L"SetupNote");
        ui.about_version=named<wuxc::TextBlock>(L"AboutVersion"); ui.about_builds=named<wuxc::TextBlock>(L"AboutBuilds"); ui.about_update_note=named<wuxc::TextBlock>(L"AboutUpdateNote"); ui.uninstall_note=named<wuxc::TextBlock>(L"UninstallNote");
        ui.consent_diag=named<wuxc::CheckBox>(L"ConsentDiag"); ui.consent_capture=named<wuxc::CheckBox>(L"ConsentCapture"); ui.consent_background=named<wuxc::CheckBox>(L"ConsentBackground");
        ui.consent_shell=named<wuxc::CheckBox>(L"ConsentShell"); ui.consent_flyouts=named<wuxc::CheckBox>(L"ConsentFlyouts"); ui.consent_banners=named<wuxc::CheckBox>(L"ConsentBanners");
        ui.consent_jumplists=named<wuxc::CheckBox>(L"ConsentJumpLists"); ui.consent_dwm=named<wuxc::CheckBox>(L"ConsentDwm");
        ui.setup_fps=named<wuxc::ComboBox>(L"SetupFps"); ui.setup_shield=named<wux::FrameworkElement>(L"SetupShield");
        ui.setup_disclosure=named<wuxc::Button>(L"SetupDisclosure"); ui.setup_go=named<wuxc::Button>(L"SetupGo"); ui.setup_pwsh_download=named<wuxc::Button>(L"SetupPwshDownload"); ui.about_disclosure=named<wuxc::Button>(L"AboutDisclosure");
        ui.about_folder=named<wuxc::Button>(L"AboutFolder"); ui.about_github=named<wuxc::Button>(L"AboutGitHub"); ui.about_check_update=named<wuxc::Button>(L"AboutCheckUpdate"); ui.about_update_download=named<wuxc::Button>(L"AboutUpdateDownload"); ui.uninstall_start=named<wuxc::HyperlinkButton>(L"UninstallStart"); ui.uninstall_yes=named<wuxc::Button>(L"UninstallYes"); ui.uninstall_no=named<wuxc::Button>(L"UninstallNo");
        build_parts(); wire(); apply_theme();
        try {
            std::wstring icon_path=g_root+L"\\glassglow-icon.ico";
            for(auto& ch:icon_path) if(ch==L'\\') ch=L'/';
            wux::Media::Imaging::BitmapImage brand;
            brand.UriSource(winrt::Windows::Foundation::Uri(winrt::hstring(L"file:///"+icon_path)));
            ui.brand_icon.Source(brand);
            log_line(L"brand icon: "+g_root+L"\\glassglow-icon.ico");
        } catch(...) { log_line(L"brand icon: failed to load local ico"); }
        ui.source.Content(ui.root);
        { std::lock_guard lock(g_view_lock); ui.was_set_up=g_view.state.consent; }
        ui.nav.SelectedIndex(ui.was_set_up ? page_status : page_setup); apply_view(); place_island();
        ShowWindow(window,SW_SHOW); SetForegroundWindow(window);
        log_line(L"window opened in "+std::to_wstring(GetTickCount64()-begun)+L" ms; "+memory_text());
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)) {
            BOOL handled=FALSE;
            if(ui.native) ui.native->PreTranslateMessage(&msg,&handled);
            if(!handled) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        }
    } catch(winrt::hresult_error const& e) {
        log_line(L"window: XAML failed: "+std::wstring(e.message()));
        if(IsWindow(window)) DestroyWindow(window);
    }
    // Let XAML go (P5): every control first, then the source, then the manager.
    g_hwnd=nullptr; g_ui=nullptr;
    auto source=std::move(ui.source); auto manager=std::move(ui.manager);
    ui=Ui{};
    try { if(source) source.Close(); } catch(...) {}
    source=nullptr;
    try { if(manager) manager.Close(); } catch(...) {}
    manager=nullptr;
    log_line(L"window closed after "+std::to_wstring((GetTickCount64()-g_opened_at)/1000)+L" s; "+memory_text());
    return 0;
}
// GlassGlow.exe --window: one window per user session; a second one brings the first to the front.
static int process_main(HINSTANCE instance) {
    const HANDLE single=CreateMutexW(nullptr,TRUE,L"Local\\LiquidGlassPanelWindow");
    if(GetLastError()==ERROR_ALREADY_EXISTS) {
        if(const HWND w=FindWindowW(L"LiquidGlassPanelWindow",nullptr)) { ShowWindow(w,IsIconic(w) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(w); }
        return 0;
    }
    g_window_process=true; g_no_icon=true;
    if(!common_start(instance,L"LiquidGlassPanelWorker",L"window start")) return 1;
    g_state=read_state(); read_profiles(); publish_view();
    SetTimer(g_window,1 /*timer_poll*/,1000,nullptr);
    const int code=window_main();
    g_channel.reset();
    if(single) { ReleaseMutex(single); CloseHandle(single); }
    ExitProcess(UINT(code)); // the worker and the watcher are blocked threads
}
} // namespace lg_window

// In the window's process: its own window shows the new view. In the tray: the window's process, if open, is told how
// many changes are pending and the last failure.
static void notify_window() {
    if(g_window_process) { if(const HWND w=lg_window::g_hwnd) PostMessageW(w,lg_window::msg_view,0,0); return; }
    const HWND w=FindWindowW(L"LiquidGlassPanelWindow",nullptr); if(!w) return;
    std::wstring text=std::to_wstring(g_pending)+L"\t"+g_last_failure+L"\t"+g_dwm_result;
    COPYDATASTRUCT data{0x4C48,DWORD(text.size()*sizeof(wchar_t)),text.data()};
    DWORD_PTR result=0; SendMessageTimeoutW(w,WM_COPYDATA,0,LPARAM(&data),SMTO_ABORTIFHUNG,1000,&result);
}
// The tray: the window's process started (or the open window brought to the front), and closed.
static void open_window() {
    if(const HWND w=FindWindowW(L"LiquidGlassPanelWindow",nullptr)) { ShowWindow(w,IsIconic(w) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(w); return; }
    AllowSetForegroundWindow(ASFW_ANY);
    wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr,exe,MAX_PATH);
    std::wstring line=L"\""+std::wstring(exe)+L"\" --window"+(lg_window::g_theme_option==L"system" ? std::wstring() : L" --window-theme "+lg_window::g_theme_option);
    STARTUPINFOW si{}; si.cb=sizeof(si); PROCESS_INFORMATION pi{};
    if(CreateProcessW(exe,line.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)) { log_line(L"window process started (pid "+std::to_wstring(pi.dwProcessId)+L")"); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    else log_line(L"window process not started ("+std::to_wstring(GetLastError())+L")");
}
static void close_window() { if(const HWND w=FindWindowW(L"LiquidGlassPanelWindow",nullptr)) PostMessageW(w,WM_CLOSE,0,0); }
