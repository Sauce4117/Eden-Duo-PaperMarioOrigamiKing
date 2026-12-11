<#
.SYNOPSIS
    Build the OrigamiKing v0.1.6 Eden Duo companion package (.dsmod.zip) and
    optionally deploy it over ADB to an attached Android handheld (e.g. AYN Thor).

.PARAMETER BuildOnly
    Build and verify dist/0100A3900C3E2000-OrigamiKing-0.1.6.dsmod.zip without
    pushing to an Android device via ADB.

.PARAMETER Serial
    Optional ADB device serial when multiple Android devices are connected.
#>
[CmdletBinding()]
param(
    [switch]$BuildOnly,
    [string]$Serial = ""
)

$ErrorActionPreference = "Stop"

$RepoRoot    = Split-Path -Parent $PSScriptRoot
$TitleId     = "0100A3900C3E2000"
$PkgName     = "OrigamiKing"
$Version     = "0.3.0"
$MinRuntime  = 18
$ArchiveName = "$TitleId-$PkgName-$Version.dsmod.zip"

$PackageDir  = Join-Path $RepoRoot "package"
$DistDir     = Join-Path $RepoRoot "dist"
$RawArchive  = Join-Path $DistDir "$TitleId.dsmod.zip"
$FinalArchive = Join-Path $DistDir $ArchiveName
$RemotePath  = "/sdcard/Download/$ArchiveName"

$ManifestGen = Join-Path $RepoRoot "scripts\build_manifest.py"
$Packager    = Join-Path $RepoRoot "refs\eden-duo-companions\tools\build_dualscreen_package.py"

Write-Host "==> [1/3] Regenerating dualscreen/manifest.json..." -ForegroundColor Cyan
& python $ManifestGen
if ($LASTEXITCODE -ne 0) {
    throw "build_manifest.py failed with exit code $LASTEXITCODE"
}

Write-Host "==> [2/3] Building & validating $ArchiveName..." -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
$PackagerArgs = @(
    $Packager,
    "--package", $PackageDir,
    "--output", $DistDir,
    "--name", $PkgName,
    "--version", $Version,
    "--min-runtime", $MinRuntime
)
$AndroidSo = Join-Path $PackageDir "dualscreen\modules\android-arm64-v8a\$TitleId.so"
if (Test-Path -LiteralPath $AndroidSo) {
    $PackagerArgs += @(
        "--module", "android-arm64-v8a=$AndroidSo",
        "--abi", "1",
        "--build-id", "E74395F066FD8CCB51EC17B39B3DA2C8CF520089000000000000000000000000"
    )
}
& python @PackagerArgs
if ($LASTEXITCODE -ne 0) {
    throw "build_dualscreen_package.py failed with exit code $LASTEXITCODE"
}

if (-not (Test-Path -LiteralPath $RawArchive)) {
    throw "Expected packager output not found: $RawArchive"
}
Move-Item -LiteralPath $RawArchive -Destination $FinalArchive -Force

$FileInfo = Get-Item -LiteralPath $FinalArchive
$Hash     = (Get-FileHash -LiteralPath $FinalArchive -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host ("    Built:  {0} ({1:N0} bytes)" -f $FinalArchive, $FileInfo.Length) -ForegroundColor Green
Write-Host ("    SHA256: {0}" -f $Hash) -ForegroundColor DarkGray

if ($BuildOnly) {
    Write-Host "==> Build-only check complete. Ready to install on AYN Thor." -ForegroundColor Green
    exit 0
}

Write-Host "==> [3/3] Checking ADB connection and deploying to $RemotePath..." -ForegroundColor Cyan
$AdbCmd = Get-Command adb -ErrorAction SilentlyContinue
if (-not $AdbCmd) {
    throw "adb not found in PATH. Install Android Platform-Tools or pass -BuildOnly."
}

$AdbLines = & adb devices 2>&1
if ($LASTEXITCODE -ne 0) {
    throw "adb devices failed: $AdbLines"
}

$Connected = @()
$Blocked   = @()
foreach ($Line in $AdbLines) {
    $Trimmed = "$Line".Trim()
    if ($Trimmed -match "^([^\s]+)\s+device$") {
        $Connected += $Matches[1]
    } elseif ($Trimmed -match "^([^\s]+)\s+(unauthorized|offline)$") {
        $Blocked += "$($Matches[1]) ($($Matches[2]))"
    }
}

if ($Connected.Count -eq 0) {
    if ($Blocked.Count -gt 0) {
        throw "ADB device detected but not ready: $($Blocked -join ', '). Unlock the handheld and accept the USB debugging prompt."
    }
    throw "No Android handheld detected by 'adb devices'. Connect your AYN Thor via USB with USB debugging enabled (or run with -BuildOnly)."
}

$TargetSerial = $Serial
if (-not $TargetSerial) {
    if ($Connected.Count -gt 1) {
        throw "Multiple ADB devices connected ($($Connected -join ', ')). Re-run with -Serial <id>."
    }
    $TargetSerial = $Connected[0]
} elseif ($Connected -notcontains $TargetSerial) {
    throw "Requested ADB serial '$TargetSerial' is not in connected devices: $($Connected -join ', ')."
}

Write-Host "    Target device: $TargetSerial" -ForegroundColor Gray
& adb -s $TargetSerial push $FinalArchive $RemotePath
if ($LASTEXITCODE -ne 0) {
    throw "adb push failed with exit code $LASTEXITCODE"
}

Write-Host "==> Deployed $ArchiveName -> $RemotePath" -ForegroundColor Green
Write-Host "    Open Eden Duo on your AYN Thor and import the archive from Downloads." -ForegroundColor DarkGray
