param(
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [string]$BuildDirectory = '',
    [string]$QtPrefixPath = ''
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $repoRoot 'build' }
$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmakeCommand) {
    $cmakeExe = $cmakeCommand.Source
} else {
    $vswhereExe = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhereExe)) { throw 'CMake not found. Add CMake to PATH or install the Visual Studio CMake component.' }
    $cmakeCandidates = @(& $vswhereExe -latest -products '*' -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe')
    if ($cmakeCandidates.Count -eq 0) { throw 'Visual Studio CMake component not found.' }
    $cmakeExe = $cmakeCandidates[0]
}
$cmakeArgs = @('-S', $repoRoot, '-B', $BuildDirectory, '-DBUILD_TESTING=ON')
if ($QtPrefixPath) { $cmakeArgs += "-DCMAKE_PREFIX_PATH=$QtPrefixPath" }
& $cmakeExe @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cmakeExe --build $BuildDirectory --config $Configuration --parallel 4
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$ctestExe = Join-Path (Split-Path -Parent $cmakeExe) 'ctest.exe'
& $ctestExe --test-dir $BuildDirectory -C $Configuration --output-on-failure
exit $LASTEXITCODE
