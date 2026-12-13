param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$BenchmarkArgs
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$context = Get-BedrockMapBuildContext
$executable = Join-Path $context.BuildDir 'benchmark\BedrockMapBenchmark.exe'
if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
    throw "Benchmark executable not found. Build it with: cmake --build build --target BedrockMapBenchmark --config Debug"
}

$toolchain = Initialize-BedrockMapToolchain -BuildDir $context.BuildDir -PreferBuildCache -Runtime
Push-Location $context.BuildDir
try {
    & $executable @BenchmarkArgs
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
