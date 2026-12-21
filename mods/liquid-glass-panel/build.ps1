# The tray panel (0.2.1-preview.1, docs/tray-panel-plan-2026-12-10.md): builds lg_panel.exe into out/verify/panel/<stamp>
# with build.json. The manifest (maxversiontested 1903, per-monitor DPI v2, common controls 6) is embedded through a .res
# file written here, which lld links as it is (no resource compiler ships with the toolchain; S2). The panel reads the
# taskbar runtime's control channel, so it is built from the same source as the runtime it ships with.
[CmdletBinding()]
param([string]$Compiler,
      # The DWM adapter's test switch for the panel (2026-12-13): udwm.dll on disk taken as having no pin, so the panel says
      # why the DWM part stays out on a PC whose files are pinned. Such a build is never shipped: pin-test.txt in it says so.
      [switch]$PinTest)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
. (Join-Path $root 'tools/toolchain.ps1')
$Compiler=Resolve-LiquidGlassClang $Compiler
$output=Join-Path $root ('out/verify/panel/'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss-fff')+$(if($PinTest){'-pintest'}))
New-Item -ItemType Directory -Force $output | Out-Null
$pinDefine=@(); if($PinTest){ $pinDefine=@('-DLG_PIN_TEST=1'); Set-Content (Join-Path $output 'pin-test.txt') 'udwm.dll taken as having no pin: a test build, never to be shipped' }

# A Win32 .res file: the empty first entry, RT_MANIFEST (24), ID 1 (the process's manifest), then the
# application icon: RT_ICON (3) IDs 1..N and RT_GROUP_ICON (14) ID 1, all en-US.
# The manifest goes in with LF line endings whatever the checkout gave it (2026-12-20): a git archive wrote CRLF where
# this PC's working tree had LF, so two builds of one commit embedded different bytes.
function Write-PanelRes([string]$manifest,[string]$icon,[string]$path) {
    $data=[Text.Encoding]::UTF8.GetBytes(([IO.File]::ReadAllText($manifest,[Text.UTF8Encoding]::new($false)) -replace "`r`n","`n"))
    $stream=[IO.MemoryStream]::new(); $w=[IO.BinaryWriter]::new($stream)
    function Entry([uint32]$size,[uint16]$type,[uint16]$name,[uint16]$flags,[uint16]$language) {
        $w.Write([uint32]$size); $w.Write([uint32]0x20)
        $w.Write([uint16]0xFFFF); $w.Write($type); $w.Write([uint16]0xFFFF); $w.Write($name)
        $w.Write([uint32]0); $w.Write($flags); $w.Write($language); $w.Write([uint32]0); $w.Write([uint32]0)
    }
    function PutData([byte[]]$bytes) {
        $w.Write($bytes); while($stream.Length % 4){ $w.Write([byte]0) }
    }
    Entry 0 0 0 0 0
    Entry ([uint32]$data.Length) 24 1 0x1030 0x0409
    PutData $data
    $ico=[IO.File]::ReadAllBytes($icon)
    if($ico.Length -lt 6 -or [BitConverter]::ToUInt16($ico,0) -ne 0 -or [BitConverter]::ToUInt16($ico,2) -ne 1){ throw "Not an ICO file: $icon" }
    $count=[BitConverter]::ToUInt16($ico,4)
    if($count -lt 1 -or $ico.Length -lt (6+16*$count)){ throw "Invalid ICO directory: $icon" }
    $group=[IO.MemoryStream]::new(); $gw=[IO.BinaryWriter]::new($group)
    $gw.Write([uint16]0); $gw.Write([uint16]1); $gw.Write([uint16]$count)
    for($i=0;$i -lt $count;++$i){
        $o=6+16*$i
        $bytes=[BitConverter]::ToUInt32($ico,$o+8); $offset=[BitConverter]::ToUInt32($ico,$o+12)
        if($bytes -eq 0 -or $offset -lt (6+16*$count) -or ([uint64]$offset+[uint64]$bytes) -gt [uint64]$ico.Length){ throw "Invalid ICO entry $i in $icon" }
        $frame=New-Object byte[] $bytes; [Array]::Copy($ico,$offset,$frame,0,$bytes)
        $gw.Write($ico,$o,8); $gw.Write([uint32]$bytes); $gw.Write([uint16](1+$i))
        Entry ([uint32]$bytes) 3 ([uint16](1+$i)) 0x1030 0x0409
        PutData $frame
    }
    $groupBytes=$group.ToArray(); $gw.Dispose(); $group.Dispose()
    Entry ([uint32]$groupBytes.Length) 14 1 0x1030 0x0409
    PutData $groupBytes
    $w.Flush(); [IO.File]::WriteAllBytes($path,$stream.ToArray())
}
$res=Join-Path ([IO.Path]::GetTempPath()) ('lg-panel-'+[guid]::NewGuid().ToString('N')+'.res')
Write-PanelRes (Join-Path $PSScriptRoot 'panel/app.manifest') (Join-Path $PSScriptRoot 'panel/glassglow-icon.ico') $res
try {
    $common=@('--target=x86_64-w64-windows-gnu','-std=c++23','-O2','-Wall','-Wextra','-Werror','-Wno-error=nonportable-include-path','-static','-DNOMINMAX','-DUNICODE','-D_UNICODE','-D_WIN32_WINNT=0x0A00','-DWINVER=0x0A00')+(Get-LiquidGlassPathMapFlags -Root $root -Compiler $Compiler)+(Get-LiquidGlassReproducibleLinkFlags)
    # The DWM adapter's folder for its pin table (2026-12-13): the panel says when Windows' DWM files have no pin.
    $includes=@(('-I'+(Join-Path $root 'include')),('-I'+(Join-Path $root 'mods/liquid-glass-taskbar/include')),('-I'+(Join-Path $root 'mods/liquid-glass-taskbar/runtime')),('-I'+(Join-Path $root 'mods/liquid-glass-dwm/adapter')))
    & $Compiler @common @pinDefine @includes -municode -mwindows (Join-Path $PSScriptRoot 'panel/panel.cpp') $res -o (Join-Path $output 'lg_panel.exe') -lwindowsapp -lole32 -loleaut32 -luuid -luser32 -lgdi32 -lshell32 -ladvapi32 -ldwmapi -lpsapi -lbcrypt -lversion -lkernel32
    if($LASTEXITCODE -ne 0){ throw 'Panel build failed' }
} finally { Remove-Item -LiteralPath $res -ErrorAction SilentlyContinue }
[ordered]@{component='panel';panel_sha256=(Get-FileHash (Join-Path $output 'lg_panel.exe')).Hash} | ConvertTo-Json | Set-Content (Join-Path $output 'build.json')
Write-Output "BUILD PASS: $output"


