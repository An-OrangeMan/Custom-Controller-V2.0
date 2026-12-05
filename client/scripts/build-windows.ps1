param(
    [string]$ToolchainRoot = "$env:USERPROFILE\.cache\rm-client-toolchain\msys64\ucrt64",
    [switch]$SkipTests
)
$ErrorActionPreference = 'Stop'
$clientRoot = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $ToolchainRoot 'bin'
if (-not (Test-Path (Join-Path $bin 'cmake.exe'))) { throw "Missing toolchain: $ToolchainRoot. See README.md." }
$env:PATH = "$bin;$env:PATH"
& "$bin\cmake.exe" -S $clientRoot -B "$clientRoot\build" -G Ninja "-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_PREFIX_PATH=$ToolchainRoot" "-DCMAKE_CXX_COMPILER=$bin\g++.exe" "-DCMAKE_MAKE_PROGRAM=$bin\ninja.exe"
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
& "$bin\cmake.exe" --build "$clientRoot\build" --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
if (-not $SkipTests) {
    & "$bin\ctest.exe" --test-dir "$clientRoot\build" --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Core tests failed' }
}
