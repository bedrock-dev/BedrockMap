<#
.SYNOPSIS
  Builds the BedrockMap test targets and runs them with CTest.
#>
param(
    [switch]$Rel,
    [string]$Filter = "",
    [ValidateRange(0, 256)]
    [int]$Jobs = 0
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$context = Get-BedrockMapBuildContext -Rel:$Rel
if (-not (Test-Path -LiteralPath (Join-Path $context.BuildDir 'CMakeCache.txt') -PathType Leaf)) {
    throw "$($context.BuildDir) is not configured. Run ./scripts/build.ps1 first."
}

$toolchain = Initialize-BedrockMapToolchain -BuildDir $context.BuildDir -PreferBuildCache -Runtime
Invoke-BedrockMapConfigure -BuildContext $context -Toolchain $toolchain
Invoke-BedrockMapBuild -BuildContext $context -Target BedrockMapTests -Jobs $Jobs

$ctestArguments = @('--test-dir', $context.BuildDir, '-C', $context.Configuration, '--output-on-failure')
if ($Filter) { $ctestArguments += @('-R', $Filter) }
& ctest @ctestArguments
exit $LASTEXITCODE
