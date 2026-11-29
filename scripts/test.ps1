param(
    [switch]$NoSanitize,
    [switch]$WithExamples,
    [switch]$CTest,
    [switch]$UpdateSnapshots,
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$DoctestArgs
)

$ErrorActionPreference = "Stop"

$RootDir = Split-Path -Parent $PSScriptRoot
$Sanitize = if ($NoSanitize) { "OFF" } else { "ON" }
$BuildDir = if ($NoSanitize) { Join-Path $RootDir "build-tests-windows-nosan" } else { Join-Path $RootDir "build-tests-windows" }
$Examples = if ($WithExamples) { "ON" } else { "OFF" }

$PrevUpdateSnapshots = $env:UPDATE_SNAPSHOTS
try {
    if ($UpdateSnapshots) {
        $env:UPDATE_SNAPSHOTS = "1"
    }

    cmake -S $RootDir -B $BuildDir `
        "-DCMAKE_BUILD_TYPE=Debug" `
        "-DCPPTUI_BUILD_TESTS=ON" `
        "-DCPPTUI_BUILD_EXAMPLES=$Examples" `
        "-DCPPTUI_SANITIZE=$Sanitize"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    cmake --build $BuildDir --config Debug --parallel
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    if ($CTest) {
        ctest --test-dir $BuildDir -C Debug --output-on-failure
        exit $LASTEXITCODE
    } else {
        $Exe = Join-Path $BuildDir "Debug\cpptui_tests.exe"
        if (-not (Test-Path $Exe)) {
            $Exe = Join-Path $BuildDir "cpptui_tests.exe"
        }
        & $Exe @DoctestArgs
        exit $LASTEXITCODE
    }
} finally {
    if ($null -eq $PrevUpdateSnapshots) {
        Remove-Item Env:\UPDATE_SNAPSHOTS -ErrorAction SilentlyContinue
    } else {
        $env:UPDATE_SNAPSHOTS = $PrevUpdateSnapshots
    }
}
