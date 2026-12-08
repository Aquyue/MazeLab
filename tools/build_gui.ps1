param(
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [string]$QtPrefixPath = '',
    [string]$BuildDirectory = '',
    [switch]$SkipTests
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $repoRoot 'build-gui' }
if (-not $QtPrefixPath) {
    $manifestPath = Join-Path $repoRoot 'build-tools\gui-toolchain.json'
    if (-not (Test-Path -LiteralPath $manifestPath)) { throw 'Pass -QtPrefixPath pointing to your Qt 6 MSVC 2022 64-bit kit.' }
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    $QtPrefixPath = Join-Path $repoRoot $manifest.qtPrefixRelative
}
if (-not (Test-Path -LiteralPath (Join-Path $QtPrefixPath 'lib\cmake\Qt6Widgets\Qt6WidgetsConfig.cmake'))) { throw 'Qt Widgets development files were not found in the selected kit.' }
$vswhereExe = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhereExe)) { throw 'Visual Studio 2022 with C++ tools is required.' }
$vsRoot = & $vswhereExe -latest -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsRoot) { throw 'Visual Studio 2022 C++ tools were not found.' }
$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmakeCommand) { $cmakeExe = $cmakeCommand.Source } else { $cmakeExe = Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' }
if (-not (Test-Path -LiteralPath $cmakeExe)) { throw 'Install CMake or the Visual Studio CMake component.' }
$msvcVersion = Get-ChildItem -LiteralPath (Join-Path $vsRoot 'VC\Tools\MSVC') -Directory | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty Name
$qtBin = Join-Path $QtPrefixPath 'bin'
$originalPath = $env:PATH
try {
    $env:PATH = $qtBin + ';' + $originalPath
    & $cmakeExe -S $repoRoot -B $BuildDirectory -G 'Visual Studio 17 2022' -A x64 -T "version=$msvcVersion" "-DCMAKE_PREFIX_PATH=$QtPrefixPath" -DMAZELAB_ENABLE_QT=ON -DBUILD_TESTING=ON
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $cmakeExe --build $BuildDirectory --config $Configuration --parallel 4
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    if (-not $SkipTests) {
        $ctestExe = Join-Path (Split-Path -Parent $cmakeExe) 'ctest.exe'
        & $ctestExe --test-dir $BuildDirectory -C $Configuration --output-on-failure
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    $exe = Join-Path $BuildDirectory ($Configuration + '\MazeLab.exe')
    if (-not (Test-Path -LiteralPath $exe)) { throw 'MazeLab GUI executable was not produced.' }
    $deployer = Join-Path $qtBin 'windeployqt.exe'
    if (Test-Path -LiteralPath $deployer) {
        $mode = if ($Configuration -eq 'Debug') { '--debug' } else { '--release' }
        & $deployer $mode --compiler-runtime --no-translations $exe
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    Write-Output ('GUI executable: ' + $exe)
} finally { $env:PATH = $originalPath }
