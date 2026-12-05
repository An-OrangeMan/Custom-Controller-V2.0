param([ValidateRange(1024, 65535)][int]$Port = 3333, [switch]$NoDialog)
$ErrorActionPreference = 'Stop'
$clientRoot = Split-Path -Parent $PSScriptRoot
$python = Join-Path $clientRoot '.venv\Scripts\python.exe'
$exe = Join-Path $clientRoot 'dist\RMTerminal\RMTerminal.exe'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$runDir = Join-Path $clientRoot "logs\demo-$stamp"
New-Item -ItemType Directory -Path $runDir -Force | Out-Null
$ready = Join-Path $runDir 'ready.json'
$simulator = $null
$launchMutex = $null
$ownsMutex = $false

function Find-ExistingClient {
    # Match both executable and the complete port argument; never reuse another project.
    $portPattern = '(?<!\S)--port(?:\s+|=)"?' + $Port + '"?(?=\s|$)'
    foreach ($candidate in Get-CimInstance Win32_Process -Filter "Name='RMTerminal.exe'") {
        if ($candidate.ExecutablePath -ieq $exe -and $candidate.CommandLine -match $portPattern) {
            $process = Get-Process -Id $candidate.ProcessId -ErrorAction SilentlyContinue
            if ($null -ne $process -and -not $process.HasExited -and $process.MainWindowHandle -ne 0) {
                return $process
            }
        }
    }
    return $null
}

function Show-ExistingClient($Process) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class RMTerminalWindow {
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr window);
    [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr window, int command);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
}
'@
    $window = $Process.MainWindowHandle
    if ([RMTerminalWindow]::IsIconic($window)) {
        [RMTerminalWindow]::ShowWindowAsync($window, 9) | Out-Null
    }
    [RMTerminalWindow]::SetForegroundWindow($window) | Out-Null
    @{ event='reused_existing'; client_pid=$Process.Id; port=$Port } |
        ConvertTo-Json -Compress | Set-Content -LiteralPath (Join-Path $runDir 'launcher.json') -Encoding utf8
}

try {
    if (-not (Test-Path -LiteralPath $python)) { throw 'Missing Python environment. Follow client/README.md.' }
    if (-not (Test-Path -LiteralPath $exe)) { throw 'Missing packaged client. Run build-windows.ps1 and package-windows.py first.' }
    # Keep ownership for the whole demo lifetime, including startup and shutdown.
    $hasher = [System.Security.Cryptography.SHA256]::Create()
    try {
        $key = [BitConverter]::ToString($hasher.ComputeHash([Text.Encoding]::UTF8.GetBytes($exe.ToLowerInvariant() + ':' + $Port))).Replace('-', '')
    } finally { $hasher.Dispose() }
    $launchMutex = New-Object System.Threading.Mutex($false, ('Local\RMTerminalDemo-' + $key))
    try { $ownsMutex = $launchMutex.WaitOne(0) }
    catch [System.Threading.AbandonedMutexException] { $ownsMutex = $true }
    if (-not $ownsMutex) {
        $deadline = (Get-Date).AddSeconds(20)
        do {
            $existing = Find-ExistingClient
            if ($null -ne $existing) { Show-ExistingClient $existing; return }
            Start-Sleep -Milliseconds 100
        } while ((Get-Date) -lt $deadline)
        throw "The demo on port $Port is still starting or closing. Try again shortly."
    }
    # Also recognize windows created by older launchers that did not use the mutex.
    $existing = Find-ExistingClient
    if ($null -ne $existing) { Show-ExistingClient $existing; return }
    # Do not silently reuse an unrelated broker already occupying this port.
    $probe = New-Object System.Net.Sockets.TcpClient
    try { $probe.Connect('127.0.0.1', $Port); $occupied = $true } catch { $occupied = $false } finally { $probe.Dispose() }
    if ($occupied) { throw "Port $Port is in use, but no matching RM Terminal window was found. Close the program using that port or run this script with -Port 13333." }
    $simArgs = '-m sim.simulator --port {0} --log "{1}" --ready-file "{2}"' -f $Port,(Join-Path $runDir 'simulator.jsonl'),$ready
    $simulator = Start-Process -FilePath $python -ArgumentList $simArgs -WorkingDirectory $clientRoot -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $runDir 'simulator.stdout.log') -RedirectStandardError (Join-Path $runDir 'simulator.stderr.log')
    $deadline = (Get-Date).AddSeconds(15)
    while (-not (Test-Path -LiteralPath $ready)) {
        $simulator.Refresh()
        if ($simulator.HasExited) { throw "Simulator failed to start. See $runDir" }
        if ((Get-Date) -gt $deadline) { throw "Simulator startup timeout. See $runDir" }
        Start-Sleep -Milliseconds 100
    }
    $clientArgs = '--connect --port {0} --log "{1}"' -f $Port,(Join-Path $runDir 'client.jsonl')
    $app = Start-Process -FilePath $exe -ArgumentList $clientArgs -WorkingDirectory $clientRoot -PassThru
    $app.WaitForExit()
    if ($app.ExitCode -ne 0) { throw "Client exited with code $($app.ExitCode). See $runDir" }
} catch {
    $_ | Out-String | Set-Content -LiteralPath (Join-Path $runDir 'launch-error.txt') -Encoding utf8
    if ($NoDialog) { [Console]::Error.WriteLine($_.Exception.Message) }
    else {
        Add-Type -AssemblyName PresentationFramework
        [System.Windows.MessageBox]::Show($_.Exception.Message, 'RM Terminal') | Out-Null
    }
    exit 1
} finally {
    if ($null -ne $simulator) {
        $simulator.Refresh()
        if (-not $simulator.HasExited) { Stop-Process -Id $simulator.Id }
    }
    if ($null -ne $launchMutex) {
        if ($ownsMutex) { $launchMutex.ReleaseMutex() }
        $launchMutex.Dispose()
    }
}
