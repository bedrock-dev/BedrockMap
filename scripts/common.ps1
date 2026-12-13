# Shared environment and build helpers. Dot-source this file; it only defines
# functions and constants and does not change the caller's environment.

$script:BedrockMapRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))

function Get-BedrockMapRoot {
    return $script:BedrockMapRoot
}

function Resolve-BedrockMapPath {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path,
        [string]$BasePath = $script:BedrockMapRoot
    )

    $candidate = if ([IO.Path]::IsPathRooted($Path)) { $Path } else { Join-Path $BasePath $Path }
    return [IO.Path]::GetFullPath($candidate)
}

function Get-BedrockMapBuildContext {
    param(
        [switch]$Rel,
        [string]$BuildDir = ""
    )

    $directory = if ($BuildDir) {
        Resolve-BedrockMapPath $BuildDir
    } else {
        Join-Path $script:BedrockMapRoot $(if ($Rel) { 'build_rls' } else { 'build' })
    }
    $configuration = if ($Rel) { 'Release' } else { 'Debug' }

    return [pscustomobject]@{
        ProjectRoot = $script:BedrockMapRoot
        BuildDir = [IO.Path]::GetFullPath($directory)
        Configuration = $configuration
        Executable = Join-Path $directory 'BedrockMap.exe'
    }
}

function Get-BedrockMapCmakeCacheValue {
    param(
        [Parameter(Mandatory = $true)]
        [string]$BuildDir,
        [Parameter(Mandatory = $true)]
        [string]$Name
    )

    $cachePath = Join-Path $BuildDir 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cachePath -PathType Leaf)) { return $null }

    $pattern = '^' + [regex]::Escape($Name) + ':[^=]+=(.*)$'
    $entry = Select-String -LiteralPath $cachePath -Pattern $pattern | Select-Object -First 1
    if ($entry) { return $entry.Matches[0].Groups[1].Value }
    return $null
}

function Test-BedrockMapQtInstallation {
    param([string]$QtPath)

    return (Test-Path -LiteralPath (Join-Path $QtPath 'bin\Qt6Core.dll') -PathType Leaf) -and
        (Test-Path -LiteralPath (Join-Path $QtPath 'lib\cmake\Qt6\Qt6Config.cmake') -PathType Leaf)
}

function Get-BedrockMapComparablePath {
    param([Parameter(Mandatory = $true)][string]$Path)
    return [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

function Resolve-BedrockMapQtPath {
    param(
        [string]$QtRoot = "",
        [string]$BuildDir = "",
        [switch]$PreferBuildCache
    )

    $cachedQtRoot = $null
    if ($BuildDir) {
        $qtCmakeDir = Get-BedrockMapCmakeCacheValue -BuildDir $BuildDir -Name 'Qt6_DIR'
        if ($qtCmakeDir) {
            $cachedQtRoot = [IO.Path]::GetFullPath((Join-Path $qtCmakeDir '../../..'))
        }
    }

    $candidates = if ($PreferBuildCache) {
        @($cachedQtRoot, $QtRoot, $env:QT_ROOT)
    } else {
        @($QtRoot, $env:QT_ROOT, $cachedQtRoot)
    }
    foreach ($candidate in $candidates) {
        if ([string]::IsNullOrWhiteSpace($candidate)) { continue }
        $resolved = [IO.Path]::GetFullPath($candidate.Trim('"'))
        if (Test-BedrockMapQtInstallation $resolved) { return $resolved }
    }

    throw 'The Qt mingw_64 installation was not found. Set QT_ROOT or configure the build directory first.'
}

function Resolve-BedrockMapMingwBin {
    param([string]$QtPath = "")

    if ($env:MINGW_ROOT) {
        $bin = Join-Path $env:MINGW_ROOT.Trim('"') 'bin'
        if (Test-Path -LiteralPath (Join-Path $bin 'g++.exe') -PathType Leaf) {
            return (Resolve-Path -LiteralPath $bin).Path
        }
        throw "MINGW_ROOT does not contain bin\g++.exe: $env:MINGW_ROOT"
    }
    if (!$QtPath) { $QtPath = $env:QT_ROOT }
    if (!$QtPath) { throw 'QT_ROOT or MINGW_ROOT is required to locate the Qt MinGW toolchain.' }

    $tools = Join-Path $QtPath.Trim('"') '..\..\Tools'
    $candidates = @(Get-ChildItem -LiteralPath $tools -Directory -Filter 'mingw*_64' -ErrorAction SilentlyContinue |
            Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'bin\g++.exe') })

    # Match the GCC version used to build Qt before falling back to the newest
    # installed toolchain.
    $qconfig = Join-Path $QtPath.Trim('"') 'mkspecs\qconfig.pri'
    if (Test-Path -LiteralPath $qconfig -PathType Leaf) {
        $config = Get-Content -LiteralPath $qconfig -Raw
        $major = [regex]::Match($config, '(?m)^QT_GCC_MAJOR_VERSION\s*=\s*(\d+)').Groups[1].Value
        $minor = [regex]::Match($config, '(?m)^QT_GCC_MINOR_VERSION\s*=\s*(\d+)').Groups[1].Value
        $patch = [regex]::Match($config, '(?m)^QT_GCC_PATCH_VERSION\s*=\s*(\d+)').Groups[1].Value
        if ($major -and $minor -and $patch) {
            $expectedName = 'mingw{0}{1}{2}_64' -f $major, $minor, $patch
            $match = $candidates | Where-Object Name -EQ $expectedName | Select-Object -First 1
            if ($match) { return (Join-Path $match.FullName 'bin') }
        }
    }

    $candidate = $candidates | Sort-Object Name -Descending | Select-Object -First 1
    if ($candidate) { return (Join-Path $candidate.FullName 'bin') }
    throw "Qt's MinGW toolchain was not found under $tools. Install it with the Qt maintenance tool or set MINGW_ROOT."
}

function Set-BedrockMapToolPath {
    param([string[]]$Prefixes)

    $legacyPattern = '(?i)[\\/](?:msys(?:2|64)?|ucrt64)[\\/]'
    $existing = @($env:PATH -split ';' | Where-Object { $_ -and $_ -notmatch $legacyPattern })
    $env:PATH = (@($Prefixes | Where-Object { $_ }) + $existing | Select-Object -Unique) -join ';'
}

function Initialize-BedrockMapToolchain {
    param(
        [string]$QtRoot = "",
        [string]$BuildDir = "",
        [switch]$PreferBuildCache,
        [switch]$Runtime
    )

    $qtPath = Resolve-BedrockMapQtPath -QtRoot $QtRoot -BuildDir $BuildDir -PreferBuildCache:$PreferBuildCache
    $mingwBin = Resolve-BedrockMapMingwBin -QtPath $qtPath
    $qtBin = Join-Path $qtPath 'bin'
    Set-BedrockMapToolPath -Prefixes @($mingwBin, $qtBin)
    $env:QT_ROOT = $qtPath

    if ($Runtime) {
        $pluginPath = Join-Path $qtPath 'plugins'
        if (Test-Path -LiteralPath $pluginPath -PathType Container) {
            $env:QT_PLUGIN_PATH = $pluginPath
        }
        $env:QML_IMPORT_PATH = Join-Path $qtPath 'qml'
    }

    return [pscustomobject]@{
        QtPath = $qtPath
        MingwBin = $mingwBin
        CCompiler = (Join-Path $mingwBin 'gcc.exe') -replace '\\', '/'
        CxxCompiler = (Join-Path $mingwBin 'g++.exe') -replace '\\', '/'
    }
}

function Clear-BedrockMapCmakeCacheForToolchain {
    param(
        [Parameter(Mandatory = $true)]
        [string]$BuildDir,
        [Parameter(Mandatory = $true)]
        [pscustomobject]$Toolchain
    )

    $cachePath = Join-Path $BuildDir 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cachePath -PathType Leaf)) { return $false }

    $cachedCxx = Get-BedrockMapCmakeCacheValue -BuildDir $BuildDir -Name 'CMAKE_CXX_COMPILER'
    $cachedC = Get-BedrockMapCmakeCacheValue -BuildDir $BuildDir -Name 'CMAKE_C_COMPILER'
    $cachedQtCmake = Get-BedrockMapCmakeCacheValue -BuildDir $BuildDir -Name 'Qt6_DIR'
    $expectedQtCmake = Join-Path $Toolchain.QtPath 'lib\cmake\Qt6'
    $compilerChanged = ($cachedCxx -and
        (Get-BedrockMapComparablePath $cachedCxx) -ne (Get-BedrockMapComparablePath $Toolchain.CxxCompiler)) -or
        ($cachedC -and (Get-BedrockMapComparablePath $cachedC) -ne (Get-BedrockMapComparablePath $Toolchain.CCompiler)) -or
        ($cachedQtCmake -and
            (Get-BedrockMapComparablePath $cachedQtCmake) -ne (Get-BedrockMapComparablePath $expectedQtCmake))
    if (-not $compilerChanged) { return $false }

    Write-Host "Toolchain changed; resetting the CMake cache in $BuildDir."
    [IO.File]::Delete($cachePath)
    $cmakeFiles = Join-Path $BuildDir 'CMakeFiles'
    if (Test-Path -LiteralPath $cmakeFiles -PathType Container) {
        [IO.Directory]::Delete($cmakeFiles, $true)
    }
    return $true
}

function Invoke-BedrockMapConfigure {
    param(
        [Parameter(Mandatory = $true)]
        [pscustomobject]$BuildContext,
        [Parameter(Mandatory = $true)]
        [pscustomobject]$Toolchain,
        [hashtable]$Definitions = @{},
        [string[]]$UnsetVariables = @()
    )

    if (-not (Test-Path -LiteralPath $BuildContext.BuildDir -PathType Container)) {
        [void][IO.Directory]::CreateDirectory($BuildContext.BuildDir)
    }
    Clear-BedrockMapCmakeCacheForToolchain -BuildDir $BuildContext.BuildDir -Toolchain $Toolchain | Out-Null

    $cachePath = Join-Path $BuildContext.BuildDir 'CMakeCache.txt'
    $newCache = -not (Test-Path -LiteralPath $cachePath -PathType Leaf)
    $arguments = @('-S', $BuildContext.ProjectRoot, '-B', $BuildContext.BuildDir)
    if ($newCache) {
        $arguments += @('-G', 'Ninja', "-DCMAKE_C_COMPILER=$($Toolchain.CCompiler)",
            "-DCMAKE_CXX_COMPILER=$($Toolchain.CxxCompiler)")
    }

    $allDefinitions = @{ CMAKE_BUILD_TYPE = $BuildContext.Configuration }
    foreach ($entry in $Definitions.GetEnumerator()) { $allDefinitions[$entry.Key] = $entry.Value }
    foreach ($entry in $allDefinitions.GetEnumerator()) {
        $arguments += "-D$($entry.Key)=$($entry.Value)"
    }
    foreach ($name in $UnsetVariables) { $arguments += "-U$name" }

    & cmake @arguments
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)." }
}

function Invoke-BedrockMapBuild {
    param(
        [Parameter(Mandatory = $true)]
        [pscustomobject]$BuildContext,
        [string]$Target = "",
        [ValidateRange(0, 256)]
        [int]$Jobs = 0
    )

    if ($Jobs -eq 0) { $Jobs = [Environment]::ProcessorCount }
    $arguments = @('--build', $BuildContext.BuildDir, '--config', $BuildContext.Configuration,
        '--parallel', "$Jobs")
    if ($Target) { $arguments += @('--target', $Target) }

    & cmake @arguments
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed ($LASTEXITCODE)." }
}

function Update-BedrockMapTranslations {
    param([Parameter(Mandatory = $true)][string]$QtPath)

    $lupdate = Join-Path $QtPath 'bin\lupdate.exe'
    $source = Join-Path $script:BedrockMapRoot 'src'
    $translations = Join-Path $script:BedrockMapRoot 'translations'
    & $lupdate -no-obsolete -locations none -recursive $source -ts (Join-Path $translations 'zh_CN.ts') `
        (Join-Path $translations 'en.ts')
    if ($LASTEXITCODE -ne 0) { throw "Translation update failed ($LASTEXITCODE)." }
}

function Get-BedrockMapVersion {
    param([Parameter(Mandatory = $true)][string]$BuildDir)

    $version = Get-BedrockMapCmakeCacheValue -BuildDir $BuildDir -Name 'CMAKE_PROJECT_VERSION'
    $suffix = Get-BedrockMapCmakeCacheValue -BuildDir $BuildDir -Name 'BEDROCKMAP_VERSION_SUFFIX'
    $versionName = "$version$suffix"
    if (-not $version -or $versionName -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') {
        throw "The configured application version is invalid: $versionName"
    }
    return $versionName
}

function Resolve-BedrockMapFxcDirectory {
    if ($env:FXC_PATH) {
        $configured = $env:FXC_PATH.Trim('"')
        if (Test-Path -LiteralPath $configured -PathType Leaf) { return Split-Path -Parent $configured }
        if (Test-Path -LiteralPath $configured -PathType Container) { return $configured }
        throw "FXC_PATH does not point to fxc.exe or its directory: $configured"
    }

    $sdkBin = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
    $candidate = Get-ChildItem $sdkBin -Recurse -Filter fxc.exe -ErrorAction SilentlyContinue |
        Where-Object { $_.DirectoryName -like '*\x64' } |
        Sort-Object FullName -Descending |
        Select-Object -First 1
    if ($candidate) { return $candidate.DirectoryName }

    $command = Get-Command fxc.exe -ErrorAction SilentlyContinue
    if ($command) { return Split-Path -Parent $command.Source }
    throw 'fxc.exe was not found. Install the Windows SDK or set FXC_PATH.'
}
