# Original process-lifetime connection guard for our bounded diagnostics only.
function Enter-LgDiagnosticsConnection {
    param([Parameter(Mandatory)][string]$Identity)
    if ($Identity -notmatch '^[a-zA-Z0-9-]{1,120}$') { throw 'Invalid diagnostics lease identity' }
    $mutex = [Threading.Mutex]::new($false, "Local\LiquidGlassDiagnostics-$Identity")
    $owned = $false
    try {
        try { $owned = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $owned = $true; throw 'Previous diagnostics controller abandoned the lease; inspect the host before reconnecting.' }
        if (!$owned) { throw 'Another Liquid Glass diagnostic controller owns this host.' }
        $marker = Join-Path ([IO.Path]::GetTempPath()) "LiquidGlassDiagnostics-$Identity.pending"
        if (Test-Path -LiteralPath $marker) {
            # One recovery path, evidence based (2026-12-23): a marker left by a session that was killed rather than
            # stopped is recovered only when it is old, no session host runs, and the mutex above says no controller
            # is live. It is renamed, never deleted, so the unconfirmed cleanup stays on record.
            $stamp = $null
            try {
                $text = Get-Content -LiteralPath $marker -Raw -ErrorAction Stop
                if ($text -match 'utc=([0-9T:\-\.Z]+)') {
                    $stamp = [DateTime]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture, [Globalization.DateTimeStyles]::RoundtripKind)
                }
            } catch {}
            if (!$stamp) { try { $stamp = (Get-Item -LiteralPath $marker).LastWriteTimeUtc } catch {} }
            $age = if ($stamp) { [int](([DateTime]::UtcNow - $stamp.ToUniversalTime()).TotalSeconds) } else { -1 }
            $controllers = @(Get-Process -Name session_host -ErrorAction SilentlyContinue).Count
            if ($age -gt 180 -and $controllers -eq 0) {
                $stale = $marker + '.stale-' + [DateTime]::Now.ToString('yyyyMMddHHmmss')
                Move-Item -LiteralPath $marker -Destination $stale -ErrorAction Stop
                Write-Warning "Recovered stale diagnostics marker (age ${age}s, no controller); previous cleanup unconfirmed"
            } else {
                throw 'Previous diagnostics connection has unconfirmed cleanup; reconnect refused.'
            }
        }
        return [pscustomobject]@{ Mutex=$mutex; Marker=$marker; Identity=$Identity; Begun=$false }
    } catch {
        if ($owned) { $mutex.ReleaseMutex() }
        $mutex.Dispose()
        throw
    }
}
function Start-LgDiagnosticsConnection {
    param([Parameter(Mandatory)]$Lease)
    # Persist before Initialize: its success may precede asynchronous TAP loading. Named, so a stale marker can be
    # told from a live one (2026-12-23).
    $stream = [IO.File]::Open($Lease.Marker, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try {
        $bytes = [Text.Encoding]::UTF8.GetBytes("pid=$PID`nutc=$([DateTime]::UtcNow.ToString('o'))`nidentity=$($Lease.Identity)`n")
        $stream.Write($bytes, 0, $bytes.Length)
    } finally { $stream.Dispose() }
    $Lease.Begun = $true
}
function Complete-LgDiagnosticsConnection {
    param([Parameter(Mandatory)]$Lease)
    if (!$Lease.Begun) { throw 'Diagnostics connection was not started' }
    Remove-Item -LiteralPath $Lease.Marker -ErrorAction Stop
    $Lease.Begun = $false
}
function Exit-LgDiagnosticsConnection {
    param([Parameter(Mandatory)]$Lease)
    # Never erase an unconfirmed marker merely because the controller exits.
    $Lease.Mutex.ReleaseMutex(); $Lease.Mutex.Dispose()
}
