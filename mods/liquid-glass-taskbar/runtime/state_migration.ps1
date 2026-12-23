# One-time state directory migration: %LOCALAPPDATA%\LiquidGlass -> %LOCALAPPDATA%\GlassGlow.
# Copies the whole tree only when the new directory does not exist and the old one does; the old
# directory is kept. Shared by the startup/keeper/shell entry scripts, with the panel performing
# the same guarded copy under the same mutex.
function Initialize-LgStateDirectory {
    $legacy=Join-Path $env:LOCALAPPDATA 'LiquidGlass'
    $current=Join-Path $env:LOCALAPPDATA 'GlassGlow'
    if((Test-Path -LiteralPath $current) -or !(Test-Path -LiteralPath $legacy)){ return }
    $mutex=[Threading.Mutex]::new($false,'Local\GlassGlow.StateMigration')
    $locked=$false
    try {
        $locked=$mutex.WaitOne(10000)
        if(!$locked){ throw 'state directory migration lock timeout' }
        if((Test-Path -LiteralPath $current) -or !(Test-Path -LiteralPath $legacy)){ return }
        $stage=Join-Path $env:LOCALAPPDATA ('GlassGlow.migrating.'+$PID)
        if(Test-Path -LiteralPath $stage){ throw "state directory migration staging path already exists: $stage" }
        Copy-Item -LiteralPath $legacy -Destination $stage -Recurse -Force
        Move-Item -LiteralPath $stage -Destination $current -ErrorAction Stop
        $line="$([DateTime]::UtcNow.ToString('o')) migrated: copied $legacy to $current; old directory kept$([Environment]::NewLine)"
        try { [IO.File]::AppendAllText((Join-Path $current 'migration.log'),$line,(New-Object Text.UTF8Encoding $false)) } catch {}
    } finally {
        if($locked){ $mutex.ReleaseMutex() }
        $mutex.Dispose()
    }
}
Initialize-LgStateDirectory