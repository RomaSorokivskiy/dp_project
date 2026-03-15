param(
    [string]$OpenCvDir = $env:OpenCV_DIR
)

$ErrorActionPreference = "Stop"

function Resolve-OpenCvConfigDir([string]$PathHint) {
    if (-not $PathHint) { return $null }

    $candidate = Resolve-Path -LiteralPath $PathHint -ErrorAction SilentlyContinue
    if (-not $candidate) { return $null }
    $candidate = $candidate.Path

    $directFile = Join-Path $candidate "OpenCVConfig.cmake"
    if (Test-Path $directFile) {
        return $candidate
    }

    $knownDirs = @(
        $candidate,
        (Join-Path $candidate "x64/vc17"),
        (Join-Path $candidate "x64/vc17/lib"),
        (Join-Path $candidate "x64/vc16"),
        (Join-Path $candidate "x64/vc16/lib"),
        (Join-Path $candidate "x64/vc18"),
        (Join-Path $candidate "x64/vc18/lib")
    ) | Select-Object -Unique

    foreach ($dir in $knownDirs) {
        if (Test-Path (Join-Path $dir "OpenCVConfig.cmake")) {
            return $dir
        }
    }

    $found = Get-ChildItem -Path $candidate -Filter "OpenCVConfig.cmake" -Recurse -File -ErrorAction SilentlyContinue |
        Select-Object -First 1

    if ($found) {
        return $found.Directory.FullName
    }

    return $null
}

$ResolvedOpenCvDir = Resolve-OpenCvConfigDir $OpenCvDir
if (-not $ResolvedOpenCvDir) {
    throw "OpenCVConfig.cmake не знайдено. Передай -OpenCvDir шлях до OpenCV build, x64/vc17 або напряму до папки, де лежить OpenCVConfig.cmake."
}

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RootDir = Resolve-Path (Join-Path $ScriptDir "..")
$CoreDir = Join-Path $RootDir "core"
$BuildDir = Join-Path $CoreDir "out/build"
$InstallDir = Join-Path $CoreDir "out/install"

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null

Push-Location $BuildDir

cmake `
  -DCMAKE_INSTALL_PREFIX="$InstallDir" `
  -DOpenCV_DIR="$ResolvedOpenCvDir" `
  "$CoreDir"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

cmake --build . --config Release
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

cmake --install . --config Release
if ($LASTEXITCODE -ne 0) { throw "CMake install failed." }

Pop-Location

Write-Host "Core build complete: $InstallDir"
Write-Host "Resolved OpenCV_DIR: $ResolvedOpenCvDir"
