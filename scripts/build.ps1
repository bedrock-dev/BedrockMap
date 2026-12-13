param(
    [switch]$Rel,
    [ValidateRange(0, 256)]
    [int]$Jobs = 0,
    [switch]$Run
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$context = Get-BedrockMapBuildContext -Rel:$Rel
$toolchain = Initialize-BedrockMapToolchain -BuildDir $context.BuildDir
$fxcDirectory = Resolve-BedrockMapFxcDirectory
Set-BedrockMapToolPath -Prefixes @($fxcDirectory)

Update-BedrockMapTranslations -QtPath $toolchain.QtPath

$fxcExecutable = Join-Path $fxcDirectory 'fxc.exe'
$fxcStamp = Join-Path $context.BuildDir '.qsb\fxc_path.txt'
$previousFxc = if (Test-Path -LiteralPath $fxcStamp -PathType Leaf) {
    (Get-Content -LiteralPath $fxcStamp -Raw).Trim()
} else {
    ''
}
if ($previousFxc -ne $fxcExecutable) {
    $qsbDir = Join-Path $context.BuildDir '.qsb'
    if (Test-Path -LiteralPath $qsbDir -PathType Container) {
        Get-ChildItem -LiteralPath $qsbDir -Filter '*.qsb' -File | Remove-Item -Force
    }
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $fxcStamp))
}

Invoke-BedrockMapConfigure -BuildContext $context -Toolchain $toolchain -Definitions @{
    BEDROCK_LEVEL_BUILD_BENCHMARKS = 'ON'
} -UnsetVariables @('BEDROCKMAP_VERSION_SUFFIX')
Invoke-BedrockMapBuild -BuildContext $context -Jobs $Jobs
Set-Content -LiteralPath $fxcStamp -Value $fxcExecutable -NoNewline

if ($Run) {
    & (Join-Path $PSScriptRoot 'run.ps1') -Rel:$Rel
    exit $LASTEXITCODE
}
