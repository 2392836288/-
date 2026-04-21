param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",

    [ValidateSet("x64", "Win32")]
    [string]$Platform = "x64",

    [ValidateSet("Build", "Rebuild", "Clean")]
    [string]$Target = "Build"
)

$ErrorActionPreference = "Stop"

function Resolve-MSBuild {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
        if ($msbuild -and (Test-Path $msbuild)) {
            return $msbuild
        }
    }

    $fallbacks = @(
        "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe",
        "C:\Program Files\Microsoft Visual Studio\17\Community\MSBuild\Current\Bin\MSBuild.exe",
        "C:\Program Files\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe",
        "C:\Program Files\Microsoft Visual Studio\17\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
    )

    foreach ($path in $fallbacks) {
        if (Test-Path $path) {
            return $path
        }
    }

    throw "MSBuild.exe not found. Install Visual Studio Build Tools or Visual Studio with C++ workload."
}

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$projectPath = Join-Path $scriptDir "WhizKidPlugin.vcxproj"

if (-not (Test-Path $projectPath)) {
    throw "Project file not found: $projectPath"
}

$msbuildPath = Resolve-MSBuild
Write-Host "Using MSBuild: $msbuildPath"
Write-Host "Project      : $projectPath"
Write-Host "Target       : $Target"
Write-Host "Configuration: $Configuration"
Write-Host "Platform     : $Platform"

& $msbuildPath $projectPath /t:$Target /p:Configuration=$Configuration /p:Platform=$Platform /m
$exitCode = $LASTEXITCODE

if ($exitCode -ne 0) {
    throw "Build failed with exit code $exitCode"
}

Write-Host "`nBuild succeeded."
