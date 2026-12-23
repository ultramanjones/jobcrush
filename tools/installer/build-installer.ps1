# build-installer.ps1
#
# Makes JobCrushSetup-<version>.exe, the one file a stranger downloads and
# runs to get Job Crush.
#
# Run it from the jobcrush folder, on one line:
#
#   powershell -ExecutionPolicy Bypass -File tools\installer\build-installer.ps1
#
# What it does:
#   1. Finds Qt, CMake, Ninja and the MinGW compiler that the Qt installer put
#      in C:\Qt. Pass -QtFolder to use a different Qt, for example
#      -QtFolder C:\Qt\6.8.3\mingw_64
#   2. Builds Job Crush in Release, in build\installer-build.
#   3. Installs it into build\installer-stage, which copies in every Qt file
#      it needs to run on a computer with no Qt.
#   4. Runs Inno Setup on JobCrush.iss. The finished installer lands in
#      build\installer-output.
#
# Needs Inno Setup 6, free from https://jrsoftware.org/isdl.php

param(
    [string]$QtFolder = "",
    [string]$AppVersion = "0.1.0"
)

$ErrorActionPreference = "Stop"
$repoFolder = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path

function Stop-WithMessage([string]$message) {
    Write-Host ""
    Write-Host $message -ForegroundColor Red
    exit 1
}

# --- 1. Find the tools --------------------------------------------------------

if ($QtFolder -eq "") {
    # The newest Qt 6 with a MinGW build, for example C:\Qt\6.8.3\mingw_64.
    $candidates = Get-ChildItem -Path "C:\Qt" -Directory -Filter "6.*" -ErrorAction SilentlyContinue |
        Sort-Object { [version]($_.Name -replace '[^0-9.]', '') } -Descending |
        ForEach-Object { Get-ChildItem -Path $_.FullName -Directory -Filter "mingw*" } |
        Select-Object -First 1
    if ($null -eq $candidates) {
        Stop-WithMessage "No Qt 6 MinGW build found in C:\Qt. Run again with -QtFolder set to your Qt folder, for example -QtFolder C:\Qt\6.8.3\mingw_64"
    }
    $QtFolder = $candidates.FullName
}
if (-not (Test-Path (Join-Path $QtFolder "bin\qmake.exe"))) {
    Stop-WithMessage "$QtFolder does not look like a Qt folder. It should hold bin\qmake.exe."
}

$toolsFolder = "C:\Qt\Tools"
$mingwFolder = Get-ChildItem -Path $toolsFolder -Directory -Filter "mingw*" -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1
$extraPaths = @(
    (Join-Path $QtFolder "bin"),
    (Join-Path $toolsFolder "CMake_64\bin"),
    (Join-Path $toolsFolder "Ninja")
)
if ($null -ne $mingwFolder) { $extraPaths += (Join-Path $mingwFolder.FullName "bin") }
$env:PATH = ($extraPaths -join ";") + ";" + $env:PATH

foreach ($tool in @("cmake", "ninja", "g++")) {
    if ($null -eq (Get-Command $tool -ErrorAction SilentlyContinue)) {
        Stop-WithMessage "Could not find $tool. Open the Qt Maintenance Tool and add CMake, Ninja and MinGW under Developer and Designer Tools."
    }
}

$innoCompiler = @(
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if ($null -eq $innoCompiler) {
    Stop-WithMessage "Inno Setup 6 is not installed. Get it free from https://jrsoftware.org/isdl.php, then run this again."
}

Write-Host "Qt:         $QtFolder"
Write-Host "Inno Setup: $innoCompiler"

# --- 2. Build -----------------------------------------------------------------

$buildFolder = Join-Path $repoFolder "build\installer-build"
$stageFolder = Join-Path $repoFolder "build\installer-stage"

cmake -S $repoFolder -B $buildFolder -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_PREFIX_PATH="$QtFolder" `
    -DJOBCRUSH_BUILD_TESTS=OFF
if ($LASTEXITCODE -ne 0) { Stop-WithMessage "CMake could not set up the build. The lines above say why." }

cmake --build $buildFolder
if ($LASTEXITCODE -ne 0) { Stop-WithMessage "The build failed. The lines above say why." }

# --- 3. Gather every file -----------------------------------------------------

if (Test-Path $stageFolder) { Remove-Item -Recurse -Force $stageFolder }
cmake --install $buildFolder --prefix $stageFolder
if ($LASTEXITCODE -ne 0) { Stop-WithMessage "Gathering the files failed. The lines above say why." }

$programFolder = Join-Path $stageFolder "bin"
foreach ($needed in @("jobcrush.exe", "jobcrush-ai-bridge.exe", "Qt6Core.dll")) {
    if (-not (Test-Path (Join-Path $programFolder $needed))) {
        Stop-WithMessage "$needed is missing from $programFolder, so the installer would be broken."
    }
}

# --- 4. Make the installer ----------------------------------------------------

& $innoCompiler "/DSourceFolder=$programFolder" "/DAppVersion=$AppVersion" (Join-Path $PSScriptRoot "JobCrush.iss")
if ($LASTEXITCODE -ne 0) { Stop-WithMessage "Inno Setup could not make the installer. The lines above say why." }

$installer = Join-Path $repoFolder "build\installer-output\JobCrushSetup-$AppVersion.exe"
Write-Host ""
Write-Host "Done. The installer is $installer" -ForegroundColor Green
