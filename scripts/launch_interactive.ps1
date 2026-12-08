<#
.SYNOPSIS
    Launch interactive Eden Duo (eden-cli.exe) with safeguards:
      - Forces Vulkan (backend=1) and disables gdbstub in sdl2-config.ini
      - Verifies Switch Pro / SDL controller bindings are present
      - Syncs package/ + local QA Windows DLL into Eden's load folder
      - Launches with --aux-virtual and EDEN_DSMOD_NO_GUEST_BRIDGE=1 so Sample() runs
      - Reports whether battle_snapshot.txt was written on exit
#>
[CmdletBinding()]
param(
    [switch]$AuxWindow,
    [switch]$EnableTas
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$EdenExe  = Join-Path $RepoRoot "local\eden\eden-cli.exe"
$BaseNsp  = Join-Path $RepoRoot "local\eden\games\Paper Mario The Origami King [0100A3900C3E2000][v0][Base].nsp"
$IniPath  = Join-Path $RepoRoot "local\eden\user\config\sdl2-config.ini"
$Snapshot = Join-Path $RepoRoot "battle_snapshot.txt"

if (-not (Test-Path -LiteralPath $EdenExe)) {
    throw "eden-cli.exe not found at $EdenExe"
}
if (-not (Test-Path -LiteralPath $BaseNsp)) {
    throw "Base NSP not found at $BaseNsp"
}

# 1. Safeguard sdl2-config.ini: Vulkan backend, no gdbstub, optional TAS recording
if (Test-Path -LiteralPath $IniPath) {
    $ini = Get-Content -LiteralPath $IniPath -Raw -Encoding UTF8
    $ini = [regex]::Replace($ini, '(?m)^backend=.*$', 'backend=1')
    $ini = [regex]::Replace($ini, '(?m)^use_gdbstub=true$', 'use_gdbstub=false')
    if ($EnableTas) {
        $ini = [regex]::Replace($ini, '(?m)^tas_enable=.*$', 'tas_enable=true')
    }
    Set-Content -LiteralPath $IniPath -Value $ini -NoNewline -Encoding UTF8
    if ($ini -notmatch 'engine:sdl') {
        Write-Warning "player_0 in sdl2-config.ini is not bound to an SDL controller."
    }
}

# 2. Sync latest package + Windows QA DLL
Push-Location $RepoRoot
try {
    & python -c "import sys; sys.path.insert(0, 'scripts'); from run_visual_qa import sync_package; sync_package()"
    if ($LASTEXITCODE -ne 0) {
        throw "sync_package failed with exit code $LASTEXITCODE"
    }

    # 3. Launch Eden Duo interactively with Sample() enabled (--aux-virtual or --aux-window)
    $env:EDEN_DSMOD_NO_GUEST_BRIDGE = "1"
    $auxFlag = if ($AuxWindow) { "--aux-window" } else { "--aux-virtual" }
    Write-Host "==> Launching eden-cli.exe ($auxFlag, Vulkan, EDEN_DSMOD_NO_GUEST_BRIDGE=1)..." -ForegroundColor Cyan
    & $EdenExe $auxFlag -g $BaseNsp

    if (Test-Path -LiteralPath $Snapshot) {
        $info = Get-Item -LiteralPath $Snapshot
        Write-Host ("==> Snapshot captured: {0} ({1:N0} bytes)" -f $info.FullName, $info.Length) -ForegroundColor Green
    } else {
        Write-Warning "battle_snapshot.txt was not created during this session. Check local\eden\user\log\eden_log.txt."
    }
} finally {
    Pop-Location
}
