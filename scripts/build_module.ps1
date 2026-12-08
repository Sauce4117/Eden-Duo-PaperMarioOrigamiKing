<#
.SYNOPSIS
    Build the OrigamiKing native C++ module for Windows x86_64 (.dll, local QA only)
    and Android arm64-v8a (.so, packaged into package/dualscreen/modules/), then
    compute SHA-256 hashes and update package/package.json and package/dualscreen/manifest.json.
#>
[CmdletBinding()]
param(
    [string]$EdenSourceRoot = "C:\Users\jhhar\OneDrive\Documents\Projects\eden-duo-build",
    [string]$BuildType = "Release"
)

$ErrorActionPreference = "Stop"

$RepoRoot   = Split-Path -Parent $PSScriptRoot
$TitleId    = "0100A3900C3E2000"
$BuildId64  = "E74395F066FD8CCB51EC17B39B3DA2C8CF520089000000000000000000000000"
$ModuleDir  = Join-Path $RepoRoot "module"
$BuildRoot  = Join-Path $ModuleDir "build"
$WinBuild   = Join-Path $BuildRoot "windows-x86_64"
$AndBuild   = Join-Path $BuildRoot "android-arm64-v8a"

$PackageDir       = Join-Path $RepoRoot "package"
$PackageJsonPath  = Join-Path $PackageDir "package.json"
$ManifestJsonPath = Join-Path $PackageDir "dualscreen\manifest.json"
$AndroidStageDir  = Join-Path $PackageDir "dualscreen\modules\android-arm64-v8a"
$AndroidStageSo   = Join-Path $AndroidStageDir "$TitleId.so"

$QaModuleDir      = Join-Path $RepoRoot "local\qa_module\windows-x86_64"
$QaModuleDll      = Join-Path $QaModuleDir "$TitleId.dll"
$QaMetaJson       = Join-Path $RepoRoot "local\qa_module\windows-x86_64.json"

# --- Locate MSVC vcvars64.bat ---
$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path -LiteralPath $VsWhere)) {
    throw "vswhere.exe not found at $VsWhere"
}
$VsPath = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $VsPath) {
    throw "Visual Studio Build Tools with C++ workload not found."
}
$VcVars64 = Join-Path $VsPath "VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path -LiteralPath $VcVars64)) {
    throw "vcvars64.bat not found at $VcVars64"
}

# --- Locate Android NDK ---
$NdkHome = $env:ANDROID_NDK_HOME
if (-not $NdkHome) {
    $NdkHome = [Environment]::GetEnvironmentVariable("ANDROID_NDK_HOME", "User")
}
if (-not $NdkHome -or -not (Test-Path -LiteralPath $NdkHome)) {
    $NdkHome = "C:\Android\ndk\android-ndk-r27d"
}
$AndroidToolchain = Join-Path $NdkHome "build\cmake\android.toolchain.cmake"
if (-not (Test-Path -LiteralPath $AndroidToolchain)) {
    throw "Android NDK toolchain not found at $AndroidToolchain"
}
$LlvmStrip = Join-Path $NdkHome "toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe"
if (-not (Test-Path -LiteralPath $LlvmStrip)) {
    throw "llvm-strip.exe not found at $LlvmStrip"
}

# ==============================================================================
# 1. Build Windows x86_64 .dll (local headless Visual QA only)
# ==============================================================================
Write-Host "==> [1/4] Building Windows x86_64 DLL ($BuildType)..." -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $WinBuild | Out-Null
$WinCmd = "`"$VcVars64`" && cmake -S `"$ModuleDir`" -B `"$WinBuild`" -G Ninja -DCMAKE_BUILD_TYPE=$BuildType -DEDEN_SOURCE_ROOT=`"$EdenSourceRoot`" && cmake --build `"$WinBuild`" --target dsmod-origamiking"
cmd /c $WinCmd
if ($LASTEXITCODE -ne 0) {
    throw "Windows x86_64 build failed with exit code $LASTEXITCODE"
}

$BuiltDll = Join-Path $WinBuild "$TitleId.dll"
if (-not (Test-Path -LiteralPath $BuiltDll)) {
    throw "Expected Windows DLL not found: $BuiltDll"
}

New-Item -ItemType Directory -Force -Path $QaModuleDir | Out-Null
Copy-Item -LiteralPath $BuiltDll -Destination $QaModuleDll -Force
$DllHash = (Get-FileHash -LiteralPath $QaModuleDll -Algorithm SHA256).Hash.ToLowerInvariant()
$DllSize = (Get-Item -LiteralPath $QaModuleDll).Length
Write-Host ("    Windows DLL: {0} ({1:N0} bytes, sha256={2})" -f $QaModuleDll, $DllSize, $DllHash) -ForegroundColor Green

# ==============================================================================
# 2. Build Android arm64-v8a .so
# ==============================================================================
Write-Host "==> [2/4] Building Android arm64-v8a SO ($BuildType)..." -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $AndBuild | Out-Null
& cmake -S $ModuleDir -B $AndBuild -G Ninja `
    "-DCMAKE_TOOLCHAIN_FILE=$AndroidToolchain" `
    -DANDROID_ABI=arm64-v8a `
    -DANDROID_PLATFORM=android-24 `
    -DANDROID_STL=c++_static `
    "-DCMAKE_BUILD_TYPE=$BuildType" `
    "-DEDEN_SOURCE_ROOT=$EdenSourceRoot"
if ($LASTEXITCODE -ne 0) {
    throw "Android CMake configure failed with exit code $LASTEXITCODE"
}

& cmake --build $AndBuild --target dsmod-origamiking
if ($LASTEXITCODE -ne 0) {
    throw "Android build failed with exit code $LASTEXITCODE"
}

$BuiltSo = Join-Path $AndBuild "$TitleId.so"
if (-not (Test-Path -LiteralPath $BuiltSo)) {
    throw "Expected Android SO not found: $BuiltSo"
}

Write-Host "==> [3/4] Stripping Android SO and staging into package/..." -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $AndroidStageDir | Out-Null
Copy-Item -LiteralPath $BuiltSo -Destination $AndroidStageSo -Force
& $LlvmStrip --strip-all $AndroidStageSo
if ($LASTEXITCODE -ne 0) {
    throw "llvm-strip failed with exit code $LASTEXITCODE"
}

$SoHash = (Get-FileHash -LiteralPath $AndroidStageSo -Algorithm SHA256).Hash.ToLowerInvariant()
$SoSize = (Get-Item -LiteralPath $AndroidStageSo).Length
Write-Host ("    Android SO:  {0} ({1:N0} bytes, sha256={2})" -f $AndroidStageSo, $SoSize, $SoHash) -ForegroundColor Green

# ==============================================================================
# 3. Update package/package.json & package/dualscreen/manifest.json (Android only)
#    and write local/qa_module/windows-x86_64.json for headless Visual QA.
# ==============================================================================
Write-Host "==> [4/4] Writing SHA-256 metadata..." -ForegroundColor Cyan

$UpdateMetaPy = @'
import json
import sys
from pathlib import Path

pkg_path = Path(sys.argv[1])
man_path = Path(sys.argv[2])
qa_path  = Path(sys.argv[3])
title_id = sys.argv[4]
build_id = sys.argv[5]
so_hash  = sys.argv[6]
dll_hash = sys.argv[7]

module_block = {
    "abi": 1,
    "build_ids": [build_id],
    "libraries": {
        "android-arm64-v8a": {
            "path": f"modules/android-arm64-v8a/{title_id}.so",
            "sha256": so_hash,
        }
    },
}

pkg = json.loads(pkg_path.read_text(encoding="utf-8"))
pkg["module"] = module_block
pkg_path.write_text(json.dumps(pkg, indent=2) + "\n", encoding="utf-8")

man = json.loads(man_path.read_text(encoding="utf-8"))
man["module"] = module_block
man_path.write_text(json.dumps(man, indent=2) + "\n", encoding="utf-8")

qa_meta = {
    "path": f"modules/windows-x86_64/{title_id}.dll",
    "sha256": dll_hash,
}
qa_path.write_text(json.dumps(qa_meta, indent=2) + "\n", encoding="utf-8")
'@

$UpdateMetaPy | & python - $PackageJsonPath $ManifestJsonPath $QaMetaJson $TitleId $BuildId64 $SoHash $DllHash
if ($LASTEXITCODE -ne 0) {
    throw "Failed to update JSON metadata with exit code $LASTEXITCODE"
}

Write-Host "==> Module build & staging complete." -ForegroundColor Green
