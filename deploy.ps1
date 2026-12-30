# VocalForge - rebuild Release and copy the VST3 to Cubase's VST3 folder.
# Run PowerShell AS ADMINISTRATOR, then: powershell -ExecutionPolicy Bypass -File deploy.ps1

$ErrorActionPreference = "Stop"

# First run: no build cache yet -> configure (downloads JUCE + builds juceaide).
if (-not (Test-Path "$PSScriptRoot\build\CMakeCache.txt")) {
    Write-Host "Configuring (first run, downloads JUCE, 2-5 min)..." -ForegroundColor Cyan
    cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -G "Visual Studio 17 2022" -A x64
    if ($LASTEXITCODE -ne 0) { Write-Error "Configure failed."; exit 1 }
}

Write-Host "Building VocalForge (Release)..." -ForegroundColor Cyan
cmake --build "$PSScriptRoot\build" --config Release
if ($LASTEXITCODE -ne 0) { Write-Error "Build failed."; exit 1 }

$src = Join-Path $PSScriptRoot "build\VocalForge_artefacts\Release\VST3\VocalForge.vst3"
$dst = "C:\Program Files\Common Files\VST3\VocalForge.vst3"

Write-Host "Copying VST3 to $dst ..." -ForegroundColor Cyan
# Close Cubase first if the file is locked.
Remove-Item -Recurse -Force $dst -ErrorAction SilentlyContinue
Copy-Item -Recurse -Force $src $dst

Write-Host "Deployed OK." -ForegroundColor Green
Write-Host "NOTE: start Cubase, then re-add / rescan VocalForge in the plugin manager." -ForegroundColor Yellow
