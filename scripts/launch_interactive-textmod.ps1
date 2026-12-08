<#
.SYNOPSIS
    Launch interactive Eden Duo (eden-cli.exe) with the custom Origami King 1.0.1
    Faster Text & First-Read Skip ExEFS patch (.pchtxt):
      - Forces Vulkan (backend=1) and disables gdbstub in sdl2-config.ini
      - Syncs package/ + local QA Windows DLL into Eden's load folder
      - Stages local/eden/user/load/0100A3900C3E2000/FasterText/exefs/1.0.1.pchtxt
      - Launches with --aux-virtual (or --aux-window) and EDEN_DSMOD_NO_GUEST_BRIDGE=1
#>
[CmdletBinding()]
param(
    [ValidateSet("1x", "2x", "4x", "8x", "instant")]
    [string]$Speed = "4x",
    [switch]$InstantFill,
    [switch]$DisableTextMod,
    [switch]$AuxWindow,
    [switch]$EnableTas
)

$ErrorActionPreference = "Stop"

$RepoRoot    = Split-Path -Parent $PSScriptRoot
$EdenExe     = Join-Path $RepoRoot "local\eden\eden-cli.exe"
$BaseNsp     = Join-Path $RepoRoot "local\eden\games\Paper Mario The Origami King [0100A3900C3E2000][v0][Base].nsp"
$IniPath     = Join-Path $RepoRoot "local\eden\user\config\sdl2-config.ini"
$TextModDir  = Join-Path $RepoRoot "local\eden\user\load\0100A3900C3E2000\FasterText"
$PchtxtPath  = Join-Path $TextModDir "exefs\1.0.1.pchtxt"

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

# 2. Stage or remove FasterText ExEFS .pchtxt
if ($DisableTextMod) {
    if (Test-Path -LiteralPath $TextModDir) {
        Remove-Item -LiteralPath $TextModDir -Recurse -Force
        Write-Host "==> Removed FasterText ExEFS patch ($TextModDir)." -ForegroundColor Yellow
    }
} else {
    $speedLines = switch ($Speed) {
        "1x"      { "// 1x base text speed (vanilla)" }
        "2x"      { "002ad1b8 08102C1E`n002ad1bc 09103C1E" }
        "4x"      { "002ad1b8 08102A1E`n002ad1bc 09103A1E" }
        "8x"      { "002ad1b8 0810281E`n002ad1bc 0910381E" }
        "instant" { "002ad3d8 1F2003D5" }
    }
    $fillLine = if ($InstantFill -and $Speed -ne "instant") {
        "`n// Auto-fill all textboxes in 1 frame`n002ad3d8 1F2003D5"
    } else {
        ""
    }

    $pchtxt = @"
@nsobid-E74395F066FD8CCB51EC17B39B3DA2C8CF520089

# Paper Mario: The Origami King [0100A3900C3E2000] v1.0.1 - Faster Text & First-Read Skip

@flag offset_shift 0x100

@enabled
// Text speed ($Speed)
$speedLines$fillLine

// Unlock B-button fast-forward and next-box advance on first-time dialogue
002ad14c 1F2003D5
002af398 1F2003D5
002af6a8 1F2003D5
002af9a8 1F2003D5
002b02a8 1F2003D5
@stop
"@
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $PchtxtPath) | Out-Null
    [System.IO.File]::WriteAllText($PchtxtPath, $pchtxt, [System.Text.UTF8Encoding]::new($false))
    Write-Host "==> Staged FasterText ExEFS patch (Speed=$Speed, InstantFill=$($InstantFill -or $Speed -eq 'instant')) at $PchtxtPath" -ForegroundColor Green
}

# 3. Sync latest package + Windows QA DLL and launch Eden Duo interactively
Push-Location $RepoRoot
try {
    & python -c "import sys; sys.path.insert(0, 'scripts'); from run_visual_qa import sync_package; sync_package()"
    if ($LASTEXITCODE -ne 0) {
        throw "sync_package failed with exit code $LASTEXITCODE"
    }

    $env:EDEN_DSMOD_NO_GUEST_BRIDGE = "1"
    $auxFlag = if ($AuxWindow) { "--aux-window" } else { "--aux-virtual" }
    Write-Host "==> Launching eden-cli.exe ($auxFlag, Vulkan, EDEN_DSMOD_NO_GUEST_BRIDGE=1)..." -ForegroundColor Cyan
    & $EdenExe $auxFlag -g $BaseNsp
} finally {
    Pop-Location
}
