$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$context = Get-BedrockMapBuildContext -Rel
$toolchain = Initialize-BedrockMapToolchain -BuildDir $context.BuildDir
$fxcDirectory = Resolve-BedrockMapFxcDirectory
Set-BedrockMapToolPath -Prefixes @($fxcDirectory)

$workspacePrefix = $context.ProjectRoot + [IO.Path]::DirectorySeparatorChar
if (-not $context.BuildDir.StartsWith($workspacePrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw "Release build directory is outside the workspace: $($context.BuildDir)"
}
if (Test-Path -LiteralPath $context.BuildDir -PathType Container) {
    [IO.Directory]::Delete($context.BuildDir, $true)
}

Update-BedrockMapTranslations -QtPath $toolchain.QtPath
Invoke-BedrockMapConfigure -BuildContext $context -Toolchain $toolchain -Definitions @{
    BEDROCK_LEVEL_BUILD_BENCHMARKS = 'ON'
} -UnsetVariables @('BEDROCKMAP_VERSION_SUFFIX')
Invoke-BedrockMapBuild -BuildContext $context

$versionName = Get-BedrockMapVersion -BuildDir $context.BuildDir
$packageName = "BedrockMap-$versionName-windows-x86_64"
$releaseDirectory = Join-Path $context.ProjectRoot $packageName
if (Test-Path -LiteralPath $releaseDirectory -PathType Container) {
    [IO.Directory]::Delete($releaseDirectory, $true)
}
[void][IO.Directory]::CreateDirectory($releaseDirectory)
# Keep the embedded DWARF line tables for in-process crash symbolization.
Copy-Item -LiteralPath $context.Executable -Destination $releaseDirectory

$windeployqt = Join-Path $toolchain.QtPath 'bin\windeployqt.exe'
Push-Location $releaseDirectory
try {
    & $windeployqt --release --no-translations --no-compiler-runtime --qmldir "$($context.ProjectRoot)\src\qml" BedrockMap.exe
    if ($LASTEXITCODE -ne 0) { throw "Qt deployment failed ($LASTEXITCODE)." }
} finally {
    Pop-Location
}

# Remove unused Controls styles and their QML trees.
$releaseRoot = [IO.Path]::GetFullPath($releaseDirectory)
$unusedStylePaths = @(
    'qml\QtQuick\Controls\FluentWinUI3',
    'qml\QtQuick\Controls\Fusion',
    'qml\QtQuick\Controls\Imagine',
    'qml\QtQuick\Controls\Material',
    'qml\QtQuick\Controls\Universal',
    'qml\QtQuick\Controls\Windows',
    'qml\QtQuick\NativeStyle'
)
foreach ($relativePath in $unusedStylePaths) {
    $targetPath = [IO.Path]::GetFullPath((Join-Path $releaseRoot $relativePath))
    if (-not $targetPath.StartsWith($releaseRoot + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to remove path outside release directory: $targetPath"
    }
    if (Test-Path -LiteralPath $targetPath -PathType Container) {
        [IO.Directory]::Delete($targetPath, $true)
    }
}
$unusedStyleLibraries = Get-ChildItem -LiteralPath $releaseRoot -Filter 'Qt6QuickControls2*.dll' -File |
    Where-Object Name -Match 'Qt6QuickControls2(?:FluentWinUI3|Fusion|Imagine|Material|Universal|Windows).*\.dll$'
foreach ($library in $unusedStyleLibraries) { [IO.File]::Delete($library.FullName) }

$distDirectory = Join-Path $context.ProjectRoot 'dist'
[void][IO.Directory]::CreateDirectory($distDirectory)

foreach ($name in @('libwinpthread-1.dll', 'libstdc++-6.dll', 'libgcc_s_seh-1.dll')) {
    $source = Join-Path $toolchain.MingwBin $name
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Required MinGW runtime not found: $source"
    }
    Copy-Item -LiteralPath $source -Destination $releaseRoot -Force
}

$archiveName = Join-Path $distDirectory "$packageName.zip"
Compress-Archive -Path $releaseDirectory -DestinationPath $archiveName -Force
$archive = Get-Item -LiteralPath $archiveName
Write-Host "Distribution archive: $archiveName"
Write-Host ('Archive size: {0:N2} MiB ({1:N0} bytes)' -f ($archive.Length / 1MB), $archive.Length)
[IO.Directory]::Delete($releaseDirectory, $true)
