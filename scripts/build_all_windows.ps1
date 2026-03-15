param(
    [string]$OpenCvDir = $env:OpenCV_DIR
)

$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RootDir = Resolve-Path (Join-Path $ScriptDir "..")

& (Join-Path $ScriptDir "build_core_windows.ps1") -OpenCvDir $OpenCvDir
if ($LASTEXITCODE -ne 0) { throw "Core build script failed." }

& (Join-Path $ScriptDir "build_ui_windows.ps1")
if ($LASTEXITCODE -ne 0) { throw "UI build script failed." }

$CoreDll = Join-Path $RootDir "core/out/install/bin/dp_core.dll"
$UiOut = Join-Path $RootDir "ui/ObjectTracker.UI/bin/Release/net8.0"

if (Test-Path $CoreDll) {
    Copy-Item $CoreDll $UiOut -Force
    Write-Host "Copied dp_core.dll to UI output."
} else {
    throw "dp_core.dll not found at $CoreDll"
}

if ($OpenCvDir -and (Test-Path $OpenCvDir)) {
    $opencvDlls = Get-ChildItem -Path $OpenCvDir -Filter "opencv_world*.dll" -Recurse -File -ErrorAction SilentlyContinue
    foreach ($dll in $opencvDlls) {
        Copy-Item $dll.FullName $UiOut -Force
        Write-Host "Copied $($dll.Name) to UI output."
    }
}
