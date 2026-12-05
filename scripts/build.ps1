param(
    [switch]$Rel,
    [ValidateRange(0, 256)]
    [int]$Jobs = 0
)

$qtPath = $env:QT_ROOT

function Resolve-FxcDirectory {
    if ($env:FXC_PATH) {
        $configured = $env:FXC_PATH.Trim('"')
        if (Test-Path -LiteralPath $configured -PathType Leaf) {
            return Split-Path -Parent $configured
        }
        if (Test-Path -LiteralPath $configured -PathType Container) {
            return $configured
        }
        throw "FXC_PATH does not point to fxc.exe or its directory: $configured"
    }

    $sdkBin = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
    $candidate = Get-ChildItem $sdkBin -Recurse -Filter fxc.exe -ErrorAction SilentlyContinue |
        Where-Object { $_.DirectoryName -like '*\x64' } |
        Sort-Object FullName -Descending |
        Select-Object -First 1
    if ($candidate) {
        return $candidate.DirectoryName
    }

    $command = Get-Command fxc.exe -ErrorAction SilentlyContinue
    if ($command) {
        return Split-Path -Parent $command.Source
    }
    throw 'fxc.exe was not found. Install the Windows SDK or set FXC_PATH.'
}

$fxcDirectory = Resolve-FxcDirectory
$env:PATH = "$fxcDirectory;$env:PATH"

# bedrock-level is built from source via add_subdirectory in CMakeLists.txt,
# so no separate pre-build step is needed (the old -BuildBL flag is gone).

# Update language files.
$lupdate = Join-Path  $qtPath "\bin\lupdate.exe"
& $lupdate -no-obsolete -locations none -recursive ./src -ts translations/zh_CN.ts translations/en.ts

# Release (-Rel) builds go to build_rls/, debug builds to build/.
$build_dir = Join-Path (Get-Location) $(if ($Rel) { "build_rls" } else { "build" })
$config_type = if ($Rel) { "Release" } else { "Debug" }
$fxcExecutable = Join-Path $fxcDirectory 'fxc.exe'
$fxcStamp = Join-Path $build_dir '.qsb\fxc_path.txt'
$previousFxc = if (Test-Path -LiteralPath $fxcStamp) {
    (Get-Content -LiteralPath $fxcStamp -Raw).Trim()
} else {
    ''
}
if ($previousFxc -ne $fxcExecutable) {
    $qsbDir = Join-Path $build_dir '.qsb'
    if (Test-Path -LiteralPath $qsbDir) {
        Get-ChildItem -LiteralPath $qsbDir -Filter '*.qsb' -File | Remove-Item -Force
    }
    New-Item -Path (Split-Path -Parent $fxcStamp) -ItemType Directory -Force | Out-Null
}

# Configure only when this build directory has no CMake cache. The generator
# is selected by the initial configure and must not be inferred from stale files.
if (!(Test-Path $build_dir)) {
    New-Item -Path $build_dir -ItemType Directory | Out-Null
}
if (!(Test-Path (Join-Path $build_dir "CMakeCache.txt"))) {
    # Use the Qt/MinGW64 toolchain available in the current environment.
    cmake -G "Ninja" -B $build_dir "-DCMAKE_BUILD_TYPE=$config_type" `
        -DBEDROCK_LEVEL_BUILD_BENCHMARKS=ON -UBEDROCKMAP_VERSION_SUFFIX .
} else {
    # Reconfigure so configure-time metadata such as the Git commit hash stays current.
    cmake -S . -B $build_dir "-DCMAKE_BUILD_TYPE=$config_type" -DBEDROCK_LEVEL_BUILD_BENCHMARKS=ON `
        -UBEDROCKMAP_VERSION_SUFFIX
}
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)." }

if ($Jobs -eq 0) {
    $Jobs = [Environment]::ProcessorCount
}
cmake --build $build_dir --config $config_type --parallel $Jobs
if ($LASTEXITCODE -eq 0) {
    Set-Content -LiteralPath $fxcStamp -Value $fxcExecutable -NoNewline
}
