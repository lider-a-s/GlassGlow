param(
    [Parameter(Mandatory)][string]$Launch,
    [Parameter(Mandatory)][string]$StateDirectory,
    [string]$Pwsh=''
)
# The keeper's task action (2026-12-23): Windows' own retry refuses anything shorter than a minute, so the task runs
# this instead of the launch directly. Three retries thirty seconds apart, and only a launch that fails at once is
# retried: a keeper that ran to its end is the session, never a failure.
$ErrorActionPreference='Continue'
if(!$Pwsh){ $Pwsh=(Get-Process -Id $PID).Path }
$arguments=@('-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',$Launch,'-Action','launch','-SettleSeconds','0','-StateDirectory',$StateDirectory)
for($attempt=1;$attempt -le 4;$attempt++){
    & $Pwsh @arguments
    $code=$LASTEXITCODE
    if($code -eq 0){ exit 0 }
    if($attempt -lt 4){ Start-Sleep -Seconds 30 }
}
exit 1
