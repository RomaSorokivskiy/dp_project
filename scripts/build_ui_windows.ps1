$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RootDir = Resolve-Path (Join-Path $ScriptDir "..")
$UiDir = Join-Path $RootDir "ui/ObjectTracker.UI"

Push-Location $UiDir
dotnet restore
if ($LASTEXITCODE -ne 0) { throw "dotnet restore failed." }

dotnet build -c Release
if ($LASTEXITCODE -ne 0) { throw "dotnet build failed." }

Pop-Location

Write-Host "UI build complete."
