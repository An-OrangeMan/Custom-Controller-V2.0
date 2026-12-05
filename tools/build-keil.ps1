param(
    [string]$UV4Path = 'D:\Application\Keil V5\UV4\UV4.exe'
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$projectFile = Join-Path $projectRoot 'firmware\mc02_single_motor\MDK-ARM\CtrBoard.uvprojx'
$logDirectory = Join-Path $projectRoot 'docs\verification'
if (-not (Test-Path -LiteralPath $UV4Path)) { throw "Keil not found: $UV4Path. Pass -UV4Path with your installation path." }
if (-not (Test-Path -LiteralPath $projectFile)) { throw "Project not found: $projectFile" }
New-Item -ItemType Directory -Path $logDirectory -Force | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$logFile = Join-Path $logDirectory "mc02-build-$stamp.log"
$startInfo = New-Object System.Diagnostics.ProcessStartInfo
$startInfo.FileName = $UV4Path
$startInfo.Arguments = '-r "' + $projectFile + '" -t "CtrBoard" -o "' + $logFile + '" -j0'
$startInfo.WorkingDirectory = Split-Path -Parent $projectFile
$startInfo.UseShellExecute = $false
$startInfo.CreateNoWindow = $true
$process = [System.Diagnostics.Process]::Start($startInfo)
$process.WaitForExit()
$buildExitCode = $process.ExitCode
$process.Dispose()
if (-not (Test-Path -LiteralPath $logFile)) { throw "Keil produced no build log (exit $buildExitCode)." }
$buildText = Get-Content -LiteralPath $logFile -Raw
Write-Output $buildText
Write-Output "Build log: $logFile"
if ($buildExitCode -gt 1 -or $buildText -notmatch '0 Error\(s\),') {
    throw "Keil build failed (exit $buildExitCode). See $logFile"
}
$artifact = Join-Path (Split-Path -Parent $projectFile) 'CtrBoard\CtrBoard.axf'
if (-not (Test-Path -LiteralPath $artifact)) { throw "Build reported success but AXF is missing: $artifact" }
Write-Output "AXF: $artifact"
exit 0
