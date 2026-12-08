param(
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [string]$BuildDirectory = '',
    [string]$QtPrefixPath = ''
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $repoRoot 'build-gui' }
$exe = Join-Path $BuildDirectory ($Configuration + '\MazeLab.exe')
if (-not (Test-Path -LiteralPath $exe)) { throw 'Build the GUI first with tools\build_gui.ps1.' }
if (-not $QtPrefixPath) {
    $manifestPath = Join-Path $repoRoot 'build-tools\gui-toolchain.json'
    if (Test-Path -LiteralPath $manifestPath) {
        $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        $QtPrefixPath = Join-Path $repoRoot $manifest.qtPrefixRelative
    }
}
$originalPath = $env:PATH
$originalPlatform = $env:QT_QPA_PLATFORM
try {
    if ($QtPrefixPath) { $env:PATH = (Join-Path $QtPrefixPath 'bin') + ';' + $originalPath }
    $env:QT_QPA_PLATFORM = 'windows'
    $process = Start-Process -FilePath $exe -WorkingDirectory $repoRoot -PassThru -WindowStyle Normal
    Write-Output ('MazeLab started. PID=' + $process.Id)
} finally {
    $env:PATH = $originalPath
    if ($null -eq $originalPlatform) { Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue } else { $env:QT_QPA_PLATFORM = $originalPlatform }
}
