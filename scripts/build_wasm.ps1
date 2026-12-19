#Requires -Version 5.1
param(
    [string]$QtRoot = 'C:\noinstall\Qt\6.11.1',
    [string]$EmsdkRoot = $(if ($env:EMSDK) { $env:EMSDK } else { Join-Path $env:USERPROFILE 'dev/emsdk-4.0.7' }),
    [string]$BuildDir = 'build_wasm',
    [ValidateRange(0, 256)]
    [int]$Jobs = 0
)

$ErrorActionPreference = 'Stop'
if ($Jobs -eq 0) { $Jobs = [Environment]::ProcessorCount }
. (Join-Path $PSScriptRoot 'common.ps1')
$sourceDir = Get-BedrockMapRoot
$qtWasm = Join-Path $QtRoot 'wasm_multithread'
$qtHost = Join-Path $QtRoot 'mingw_64'
$qtCmake = Join-Path $qtWasm 'bin/qt-cmake.bat'
$sdkConfig = Join-Path $EmsdkRoot '.emscripten'
if (-not [IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $sourceDir $BuildDir }
foreach ($required in @($qtCmake, $sdkConfig)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "Build dependency not found: $required" }
}

$buildEnvironment = @{ EMSDK = $EmsdkRoot; EM_CONFIG = $sdkConfig; QT_ROOT = $qtWasm }
$previousEnvironment = @{}
try {
    foreach ($entry in $buildEnvironment.GetEnumerator()) {
        $previousEnvironment[$entry.Key] = [Environment]::GetEnvironmentVariable($entry.Key, 'Process')
        [Environment]::SetEnvironmentVariable($entry.Key, $entry.Value, 'Process')
    }
    & $qtCmake -S $sourceDir -B $BuildDir -G Ninja '-DCMAKE_BUILD_TYPE=Release' "-DQT_HOST_PATH=$qtHost" '-UBEDROCKMAP_VERSION_SUFFIX'
    if ($LASTEXITCODE -ne 0) { throw "Wasm configure failed ($LASTEXITCODE)." }
    cmake --build $BuildDir --target BedrockMap --parallel $Jobs
    if ($LASTEXITCODE -ne 0) { throw "Wasm build failed ($LASTEXITCODE)." }
    # Name the distribution directory after the configured application version.
    $versionName = Get-BedrockMapVersion -BuildDir $BuildDir
    $distDir = Join-Path $sourceDir "dist/BedrockMap-$versionName-wasm"
    $runtimeFiles = @('index.html', 'BedrockMap.js', 'BedrockMap.wasm', 'qtloader.js', 'coi-serviceworker.js')
    foreach ($name in $runtimeFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $BuildDir $name) -PathType Leaf)) { throw "Missing wasm runtime file: $name" }
    }
    [void][IO.Directory]::CreateDirectory($distDir)
    foreach ($name in $runtimeFiles) {
        Copy-Item -LiteralPath (Join-Path $BuildDir $name) -Destination $distDir -Force
    }
    Copy-Item -LiteralPath (Join-Path $sourceDir 'web/serve.py') -Destination $distDir -Force
    # Static hosts may serve the precompressed variants with Content-Encoding.
    Add-Type -AssemblyName System.IO.Compression
    try { Add-Type -AssemblyName System.IO.Compression.Brotli -ErrorAction Stop } catch {}
    $brotliType = 'System.IO.Compression.BrotliStream' -as [type]
    $levels = [Enum]::GetNames([IO.Compression.CompressionLevel])
    $level = if ($levels -contains 'SmallestSize') { 'SmallestSize' } else { 'Optimal' }
    function Write-CompressedAsset([string]$Path, [string]$Suffix, [type]$StreamType) {
        $sourceStream = [IO.File]::OpenRead($Path)
        try {
            $output = [IO.File]::Create("$Path.$Suffix")
            try {
                $compressed = [Activator]::CreateInstance($StreamType, @($output, [IO.Compression.CompressionLevel]$level))
                try { $sourceStream.CopyTo($compressed) } finally { $compressed.Dispose() }
            } finally { $output.Dispose() }
        } finally { $sourceStream.Dispose() }
    }
    foreach ($name in @('BedrockMap.wasm', 'BedrockMap.js', 'qtloader.js')) {
        $source = Join-Path $distDir $name
        Write-CompressedAsset $source 'gz' ([IO.Compression.GZipStream])
        if ($brotliType) {
            Write-CompressedAsset $source 'br' $brotliType
        } elseif (Test-Path -LiteralPath "$source.br" -PathType Leaf) {
            Remove-Item -LiteralPath "$source.br"
        }
    }
    if (-not $brotliType) { Write-Host 'Brotli is unavailable in this PowerShell runtime. Gzip assets were generated.' }
    Write-Host "Distribution directory: $distDir"
    Write-Host "Serve with: python `"$(Join-Path $distDir 'serve.py')`""
} finally {
    foreach ($entry in $previousEnvironment.GetEnumerator()) {
        [Environment]::SetEnvironmentVariable($entry.Key, $entry.Value, 'Process')
    }
}
