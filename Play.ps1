[CmdletBinding()]
param(
    [string]$EngineRoot = $env:UE_58_ROOT,
    [switch]$BuildOnly
)

$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'Crossline.uproject'
if (-not $EngineRoot) {
    $installed = Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.8' -ErrorAction SilentlyContinue
    $EngineRoot = $installed.InstalledDirectory
}
if (-not $EngineRoot) {
    $EngineRoot = Join-Path $env:ProgramFiles 'Epic Games\UE_5.8'
}

$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
foreach ($file in @($project, $build, $editor)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Missing $file. Supply the Unreal Engine 5.8 directory using -EngineRoot."
    }
}

Push-Location -LiteralPath $PSScriptRoot
try {
    & $build CrosslineEditor Win64 Development "-Project=$project" -WaitMutex -NoPCH -NoUBA -NoXGE -MaxParallelActions=3
    if ($LASTEXITCODE -ne 0) {
        throw "CrosslineEditor build failed with exit code $LASTEXITCODE."
    }
    if (-not $BuildOnly) {
        & $editor $project -game -NoSplash
    }
}
finally {
    Pop-Location
}

