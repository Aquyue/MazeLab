param([string]$Engine=$env:MAZELAB_UE_ROOT)
$ErrorActionPreference='Stop'
if (!$Engine) { $Engine = 'F:\UE\UE_5.7' }
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root 'unreal\MazeLab3D\MazeLab3D.uproject'
$saved=Join-Path (Split-Path $project) 'Saved'
$editor=Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$dest=Join-Path $root 'build-gui-integrated\3d-checks'
$previousEncoding = [Console]::OutputEncoding
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
$sessions=@(& "$root\build-gui-integrated\Release\test_explorer.exe" $dest --four-floor --max-four-floor)
[Console]::OutputEncoding = $previousEncoding
if ($LASTEXITCODE -or $sessions.Count -ne 9) {throw "Cannot export UE test cases. Build the GUI with tests first."}
foreach ($i in 1,2,3,4,5,6,7,8) {
    $folder=Split-Path $sessions[$i]
    $name = @('Demo','Mechanics','Kruskal','Prim','Plain','FourFloorKruskal',
              'FourFloorPrim','AlgorithmView','AlgorithmView30')[ $i ]
    $extra = @()
    if ($i -lt 5) {
        $expected = Get-Content -LiteralPath "$folder\expected.txt"
        $steps,$cost = $expected[1].Split(' ')
        $extra = @("-MazeRoute=$($expected[0])", '-ExpectExit')
    } else {
        $manifest = Get-Content -Raw -Encoding UTF8 -LiteralPath $sessions[$i] | ConvertFrom-Json
        $expected = Get-Content -Raw -Encoding UTF8 -LiteralPath "$folder\$($manifest.playback)" | ConvertFrom-Json
        $steps = $expected.steps
        $cost = $expected.cost
    }
    $start = [datetime]::UtcNow
    $log = "$dest\$name.log"
    $reportPath = "$dest\$name.txt"
    & $editor $project '/Game/Maps/Dungeon?game=/Script/MazeLab3D.MazeDungeonGameMode' -game "-MazeSession=$($sessions[$i])" -windowed -ResX=1280 -ResY=800 -NoSplash -Unattended -NoSound -NoLiveCoding -MazeSmokeTest "-MazeReport=$reportPath" "-MazeScreenshot=$name.png" -RenderOffscreen -stdout -FullStdOutLogOutput @extra > $log
    $exitCode = $LASTEXITCODE
    $report = Get-Item -LiteralPath $reportPath
    $viewport = Get-Item -LiteralPath "$saved\Screenshots\WindowsEditor\$name.png"
    $lines = Get-Content -LiteralPath $report.FullName
    if ($exitCode -or $report.LastWriteTimeUtc -lt $start -or $viewport.LastWriteTimeUtc -lt $start -or
        $lines[-1] -ne 'PASS' -or !$lines[-2].EndsWith("steps=$steps cost=$cost") -or
        (Select-String -LiteralPath $log -Pattern 'missing bUsedWithInstancedStaticMeshes|Fatal error:')) {
        throw "Check $log and $reportPath"
    }
    Write-Output "$name PASS  steps=$steps cost=$cost"
}
