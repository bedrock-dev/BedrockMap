param(
    [switch]$Rel
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$context = Get-BedrockMapBuildContext -Rel:$Rel
$toolchain = Initialize-BedrockMapToolchain -BuildDir $context.BuildDir -PreferBuildCache -Runtime
if (-not (Test-Path -LiteralPath $context.Executable -PathType Leaf)) {
    throw "Executable not found: $($context.Executable). Build the project first."
}

Push-Location $context.BuildDir
try {
    # Windows PowerShell converts native stderr into terminating errors while
    # ErrorActionPreference is Stop. The application logs from its first line,
    # so merge and print the streams without aborting the child process.
    $previousPreference = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $context.Executable 2>&1 | ForEach-Object { Write-Host "$_" }
    } finally {
        $ErrorActionPreference = $previousPreference
    }
} finally {
    Pop-Location
}
exit $LASTEXITCODE
