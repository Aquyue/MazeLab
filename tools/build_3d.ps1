param([string]$Engine = $env:MAZELAB_UE_ROOT)
$ErrorActionPreference = 'Stop'
if (!$Engine) { $Engine = 'F:\UE\UE_5.7' }
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'unreal\MazeLab3D\MazeLab3D.uproject'
$extra = @()
$drive = $null
try {
    # MSVC and UBT's response files require an ASCII project path on this toolchain.
    if ($root -cmatch '[^\u0000-\u007F]') {
        $used = [System.IO.DriveInfo]::GetDrives().Name
        $letter = @('M','N','O','P','Q','R','S','T','U','V','W','X','Y','Z') |
            Where-Object { $used -notcontains ($_.ToString() + ':\') } |
            Select-Object -First 1
        if (!$letter) { throw 'An unused drive letter is required to build the UE project.' }
        $alias = $letter + ':'
        & subst.exe $alias $root
        if ($LASTEXITCODE) { throw 'Could not map the UE project to a temporary drive.' }
        $drive = $alias
        $project = "$drive\unreal\MazeLab3D\MazeLab3D.uproject"
        $extra = @('-NoUBA', '-NoUBALocal', '-NoUBTMakefiles')
    }
    & "$Engine\Engine\Build\BatchFiles\Build.bat" MazeLab3DEditor Win64 Development $project -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=3 @extra
    exit $LASTEXITCODE
} finally {
    if ($drive) { & subst.exe $drive /d }
}
