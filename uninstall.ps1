#Requires -Version 5.1
<#
.SYNOPSIS
    玻光 GlassGlow 卸载脚本，放在发行包根目录。
.DESCRIPTION
    停止任务栏守护进程、外壳宿主和面板进程；删除开机启动快捷方式和开始菜单入口；
    删除安装目录；询问是否删除 %LOCALAPPDATA%\GlassGlow 状态目录；
    若运行时 DLL 仍被资源管理器加载，提示重启资源管理器后继续清理。
#>
[CmdletBinding()]
param(
    [string]$InstallDirectory,
    [string]$StateDirectory = (Join-Path $env:LOCALAPPDATA 'GlassGlow'),
    [switch]$KeepState
)

$ErrorActionPreference = 'Stop'

if (!$InstallDirectory) {
    $InstallDirectory = Split-Path -Parent $MyInvocation.MyCommand.Path
}
$InstallDirectory = [IO.Path]::GetFullPath($InstallDirectory)
$StateDirectory = [IO.Path]::GetFullPath($StateDirectory)

function Write-WarnText([string]$Text) {
    Write-Host $Text -ForegroundColor Yellow
}

# 离开安装目录，避免当前工作目录占用安装文件夹导致无法删除。
try { Set-Location -LiteralPath $env:TEMP } catch { try { Set-Location -LiteralPath $env:SystemRoot } catch {} }
try { [Environment]::CurrentDirectory = (Get-Location).ProviderPath } catch {}

function Stop-StateProcess {
    param([string]$StateFile, [string]$IdField, [string]$StartField)
    if (!(Test-Path -LiteralPath $StateFile)) { return }
    try {
        $state = Get-Content -LiteralPath $StateFile -Raw -Encoding UTF8 | ConvertFrom-Json
        $processId = [int]$state.$IdField
        $started = [datetime]$state.$StartField
        if ($processId -le 0) { return }
        $process = Get-Process -Id $processId -ErrorAction SilentlyContinue
        if ($process -and $process.StartTime.ToUniversalTime() -eq $started.ToUniversalTime()) {
            Stop-Process -Id $processId -Force -ErrorAction SilentlyContinue
        }
    } catch {}
}

Write-Host '正在停止玻光 GlassGlow 守护进程和外壳进程...'

# 先注销守护进程的计划任务（2026-12-23）：不注销的话，卸载后仍有一个最高权限的任务能把玻璃再拉起来。
try {
    Unregister-ScheduledTask -TaskName 'GlassGlowKeeper' -Confirm:$false -ErrorAction Stop
    Write-Host '已注销计划任务：GlassGlowKeeper'
} catch {
    Write-Host ('计划任务 GlassGlowKeeper 未注销（可能本来没有）：' + $_.Exception.Message)
}

$shellScript = Join-Path $InstallDirectory 'mods\liquid-glass-start-menu\runtime\shell_glass.ps1'
if (Test-Path -LiteralPath $shellScript) {
    try {
        & $shellScript -Action stop -StateDirectory $StateDirectory 2>&1 | Out-Host
    } catch {
        Write-WarnText ('外壳停止脚本返回：' + $_.Exception.Message)
    }
}

$alwaysOn = Join-Path $InstallDirectory 'mods\liquid-glass-taskbar\runtime\always_on.ps1'
if (Test-Path -LiteralPath $alwaysOn) {
    try {
        & $alwaysOn -Action stop -StateDirectory $StateDirectory 2>&1 | Out-Host
    } catch {
        Write-WarnText ('守护停止脚本返回：' + $_.Exception.Message)
    }
}

# 停止脚本未覆盖或超时的残留进程时，按状态文件中的 PID 和启动时间确认后强制结束。
Stop-StateProcess (Join-Path $StateDirectory 'always-on\shell-glass\state.json') 'supervisor_pid' 'supervisor_start'
Stop-StateProcess (Join-Path $StateDirectory 'always-on\state.json') 'keeper_pid' 'keeper_start'

foreach ($name in @('shell_glass_host', 'session_host', 'GlassGlow')) {
    try {
        Get-Process -Name $name -ErrorAction SilentlyContinue | Where-Object {
            try {
                $_.Path -and $_.Path.StartsWith($InstallDirectory, [StringComparison]::OrdinalIgnoreCase)
            } catch {
                $false
            }
        } | Stop-Process -Force -ErrorAction SilentlyContinue
    } catch {}
}
Start-Sleep -Milliseconds 500

Write-Host '正在删除开机启动快捷方式和开始菜单入口...'
$startupDir = [Environment]::GetFolderPath('Startup')
$programsDir = [Environment]::GetFolderPath('Programs')
$shortcutPaths = @(
    (Join-Path $startupDir '玻光 GlassGlow 任务栏.lnk'),
    (Join-Path $startupDir 'Liquid Glass Taskbar.lnk'),
    (Join-Path $programsDir '玻光 GlassGlow.lnk'),
    (Join-Path $programsDir 'Liquid Glass.lnk')
)
foreach ($path in $shortcutPaths) {
    if (Test-Path -LiteralPath $path) {
        try {
            Remove-Item -LiteralPath $path -Force -ErrorAction Stop
            Write-Host ('已删除：' + $path)
        } catch {
            Write-WarnText ('无法删除：' + $path + '（' + $_.Exception.Message + '）')
        }
    }
}

function Remove-InstallTree {
    if (!(Test-Path -LiteralPath $InstallDirectory)) { return $true }
    try {
        Remove-Item -LiteralPath $InstallDirectory -Recurse -Force -ErrorAction SilentlyContinue
    } catch {}
    Start-Sleep -Milliseconds 400
    return !(Test-Path -LiteralPath $InstallDirectory)
}

Write-Host ('正在删除安装目录：' + $InstallDirectory)
if (!(Remove-InstallTree)) {
    Write-WarnText '检测到已加载的运行时 DLL 仍被资源管理器占用，安装目录暂时无法完全删除。'
    Write-Host '请打开任务管理器，右键「Windows 资源管理器」→「重新启动」，完成后按回车继续清理。'
    for ($attempt = 1; $attempt -le 3; $attempt++) {
        $answer = Read-Host '重启资源管理器后按回车继续清理；输入 Q 跳过'
        if ($answer -match '^(q|quit)$') { break }
        if (Remove-InstallTree) { break }
        Write-WarnText '仍有文件被占用，请确认资源管理器已经重启。'
    }
}

if (Test-Path -LiteralPath $InstallDirectory) {
    Write-WarnText ('安装目录仍有残留：' + $InstallDirectory)
    Write-Host '已加载的 DLL 会在重启资源管理器后释放；重启后重新运行本脚本或手动删除该目录即可彻底消失。'
} else {
    Write-Host '安装目录已删除。'
}

if (Test-Path -LiteralPath $StateDirectory) {
    Write-Host ''
    Write-Host ('状态目录：' + $StateDirectory)
    $deleteState = $false
    if (!$KeepState) {
        $stateAnswer = Read-Host '是否删除设置与状态目录？输入 Y 删除，直接回车保留（默认保留）'
        if ($stateAnswer -match '^(y|yes|是|删除)$') { $deleteState = $true }
    }
    if ($deleteState) {
        try {
            Remove-Item -LiteralPath $StateDirectory -Recurse -Force -ErrorAction Stop
            Write-Host '状态目录已删除。'
        } catch {
            Write-WarnText ('状态目录未能完全删除：' + $_.Exception.Message)
        }
    } else {
        Write-Host '状态目录已保留。'
    }
} else {
    Write-Host '状态目录不存在，无需处理。'
}

Write-Host ''
Write-Host '玻光 GlassGlow 卸载流程结束。'
Write-Host '如果资源管理器仍加载着旧运行时 DLL，请重启资源管理器或重新登录 Windows，使残留文件和玻璃效果完全消失。'
[void](Read-Host '按回车关闭')
exit 0