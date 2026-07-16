param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',
    [string]$QtDir = $env:QTDIR,
    [string]$CMakePath = '',
    [string]$WinDeployQtPath = '',
    [string]$VCRedistDir = ''
)

$ErrorActionPreference = 'Stop'

function Find-VcRuntimeDirectory {
    param([string]$Hint)

    $roots = New-Object System.Collections.Generic.List[string]
    if (-not [string]::IsNullOrWhiteSpace($Hint)) {
        $roots.Add($Hint)
    }
    if (-not [string]::IsNullOrWhiteSpace($env:VCToolsRedistDir)) {
        $roots.Add($env:VCToolsRedistDir)
    }

    $vswhereCandidates = @()
    if (-not [string]::IsNullOrWhiteSpace(${env:ProgramFiles(x86)})) {
        $vswhereCandidates += Join-Path ${env:ProgramFiles(x86)} `
            'Microsoft Visual Studio\Installer\vswhere.exe'
    }
    if (-not [string]::IsNullOrWhiteSpace($env:ProgramFiles)) {
        $vswhereCandidates += Join-Path $env:ProgramFiles `
            'Microsoft Visual Studio\Installer\vswhere.exe'
    }

    $vswhere = $vswhereCandidates |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } |
        Select-Object -First 1
    if ($vswhere) {
        $installationPath = & $vswhere -latest -products '*' `
            -requires Microsoft.VisualStudio.Component.VC.Redist.14.Latest `
            -property installationPath
        if (-not [string]::IsNullOrWhiteSpace($installationPath)) {
            $roots.Add((Join-Path $installationPath 'VC\Redist\MSVC'))
        }
    }

    foreach ($candidateRoot in $roots | Select-Object -Unique) {
        if (-not (Test-Path -LiteralPath $candidateRoot -PathType Container)) {
            continue
        }

        $resolvedRoot = (Resolve-Path -LiteralPath $candidateRoot).Path
        if (Test-Path -LiteralPath (Join-Path $resolvedRoot 'msvcp140.dll') -PathType Leaf) {
            return $resolvedRoot
        }

        $directX64 = Join-Path $resolvedRoot 'x64'
        if (Test-Path -LiteralPath $directX64 -PathType Container) {
            $directCrt = Get-ChildItem -LiteralPath $directX64 -Directory |
                Where-Object { $_.Name -like 'Microsoft.VC*.CRT' } |
                Sort-Object Name -Descending |
                Select-Object -First 1
            if ($directCrt) {
                return $directCrt.FullName
            }
        }

        $versionDirectories = Get-ChildItem -LiteralPath $resolvedRoot -Directory |
            Where-Object { $_.Name -match '^\d+(\.\d+){2,}$' } |
            Sort-Object { [version]$_.Name } -Descending
        foreach ($versionDirectory in $versionDirectories) {
            $x64Directory = Join-Path $versionDirectory.FullName 'x64'
            if (-not (Test-Path -LiteralPath $x64Directory -PathType Container)) {
                continue
            }
            $crtDirectory = Get-ChildItem -LiteralPath $x64Directory -Directory |
                Where-Object { $_.Name -like 'Microsoft.VC*.CRT' } |
                Sort-Object Name -Descending |
                Select-Object -First 1
            if ($crtDirectory) {
                return $crtDirectory.FullName
            }
        }
    }

    return $null
}

$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($QtDir)) {
    throw 'QtDir is required. Set QTDIR or pass -QtDir C:\Qt\6.8.3\msvc2022_64.'
}
$QtDir = [System.IO.Path]::GetFullPath($QtDir)
if (-not (Test-Path -LiteralPath $QtDir -PathType Container)) {
    throw "Qt directory does not exist: $QtDir"
}
$env:QTDIR = $QtDir

if ([string]::IsNullOrWhiteSpace($CMakePath)) {
    $cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
    if ($cmakeCommand) {
        $CMakePath = $cmakeCommand.Source
    } else {
        $qtRoot = Split-Path -Parent (Split-Path -Parent $QtDir)
        $CMakePath = Join-Path $qtRoot 'Tools\CMake_64\bin\cmake.exe'
    }
}
if (-not (Test-Path -LiteralPath $CMakePath -PathType Leaf)) {
    throw "CMake executable not found: $CMakePath. Add CMake to PATH or pass -CMakePath."
}
$cmake = (Resolve-Path -LiteralPath $CMakePath).Path

if ([string]::IsNullOrWhiteSpace($WinDeployQtPath)) {
    $WinDeployQtPath = Join-Path $QtDir 'bin\windeployqt.exe'
}
if (-not (Test-Path -LiteralPath $WinDeployQtPath -PathType Leaf)) {
    throw "windeployqt executable not found: $WinDeployQtPath"
}
$winDeployQt = (Resolve-Path -LiteralPath $WinDeployQtPath).Path

$preset = if ($Configuration -eq 'Release') {
    'msvc2022-qt683-release'
} else {
    'msvc2022-qt683-debug'
}

Push-Location $root
try {
    & $cmake --preset $preset
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configure failed with exit code $LASTEXITCODE"
    }

    & $cmake --build --preset $preset
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE"
    }

    $sourceExe = Join-Path $root "build\$preset\$Configuration\EngineerToolbox.exe"
    $sourcePluginDir = Join-Path $root "build\$preset\$Configuration\tool-plugins"
    $sourcePluginDlls = @(
        Get-ChildItem -LiteralPath $sourcePluginDir -Filter '*.dll' -File -ErrorAction Stop |
            Sort-Object Name
    )
    $expectedPluginNames = @(
        '10_data_converter.dll'
        '20_checksum.dll'
        '30_json_formatter.dll'
        '40_serial_terminal.dll'
        '50_tcp_client.dll'
        '60_udp.dll'
        '70_modbus.dll'
        '80_base64.dll'
        '90_regex.dll'
        '100_uuid.dll'
        '110_sqlite.dll'
        '120_ping.dll'
        '130_mqtt.dll'
        '140_http.dll'
        '150_log_viewer.dll'
    ) | Sort-Object
    $actualPluginNames = @($sourcePluginDlls.Name | Sort-Object)
    $pluginDifferences = @(Compare-Object -ReferenceObject $expectedPluginNames `
                                         -DifferenceObject $actualPluginNames)
    if ($pluginDifferences.Count -ne 0) {
        $differenceText = ($pluginDifferences | ForEach-Object {
            if ($_.SideIndicator -eq '<=') { "missing $($_.InputObject)" }
            else { "unexpected $($_.InputObject)" }
        }) -join ', '
        throw "Tool plugin set mismatch in ${sourcePluginDir}: $differenceText"
    }

    $packageStamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $packageName = "EngineerToolbox-$($Configuration.ToLowerInvariant())-$packageStamp"
    $packageDir = Join-Path $root "dist\packages\$packageName"
    $targetExe = Join-Path $packageDir 'EngineerToolbox.exe'
    $targetPluginDir = Join-Path $packageDir 'tool-plugins'

    if (Test-Path -LiteralPath $packageDir) {
        throw "Refusing to overwrite existing package directory: $packageDir"
    }
    New-Item -ItemType Directory -Force -Path $packageDir | Out-Null
    New-Item -ItemType Directory -Force -Path $targetPluginDir | Out-Null
    Copy-Item -LiteralPath $sourceExe -Destination $targetExe -Force
    $sourcePluginDlls | Copy-Item -Destination $targetPluginDir -Force

    $deployArguments = @(
        '--dir', $packageDir,
        '--no-translations'
    )
    if ($Configuration -eq 'Release') {
        $deployArguments += '--release'
    } else {
        $deployArguments += '--debug'
    }
    $targetPluginDlls = @(Get-ChildItem -LiteralPath $targetPluginDir -Filter '*.dll' -File)
    $deployArguments += @($targetExe)
    $deployArguments += @($targetPluginDlls.FullName)

    & $winDeployQt @deployArguments
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed with exit code $LASTEXITCODE"
    }

    # QtSerialBus also deploys CAN backends, but this application only exposes
    # Modbus. Likewise, the database browser intentionally supports SQLite only
    # and the application selects Qt's built-in Fusion style at startup.
    foreach ($unusedPluginDirectory in 'canbus', 'styles') {
        $unusedPath = Join-Path $packageDir $unusedPluginDirectory
        if (Test-Path -LiteralPath $unusedPath -PathType Container) {
            Remove-Item -LiteralPath $unusedPath -Recurse -Force
        }
    }
    $sqlDriverDirectory = Join-Path $packageDir 'sqldrivers'
    if (Test-Path -LiteralPath $sqlDriverDirectory -PathType Container) {
        Get-ChildItem -LiteralPath $sqlDriverDirectory -Filter '*.dll' -File |
            Where-Object { $_.Name -ne 'qsqlite.dll' } |
            Remove-Item -Force
    }

    if ($Configuration -eq 'Release') {
        $requiredRuntimeFiles = @(
            'msvcp140.dll'
            'vcruntime140.dll'
            'vcruntime140_1.dll'
        )
        $missingRuntimeFiles = @($requiredRuntimeFiles | Where-Object {
            -not (Test-Path -LiteralPath (Join-Path $packageDir $_) -PathType Leaf)
        })
        if ($missingRuntimeFiles.Count -ne 0) {
            $runtimeDirectory = Find-VcRuntimeDirectory -Hint $VCRedistDir
            if (-not $runtimeDirectory) {
                throw ('MSVC x64 runtime was not deployed. Install the Visual C++ ' +
                       'Redistributable build tools or pass -VCRedistDir.')
            }
            Get-ChildItem -LiteralPath $runtimeDirectory -Filter '*.dll' -File |
                Copy-Item -Destination $packageDir -Force
        }

        $stillMissingRuntimeFiles = @($requiredRuntimeFiles | Where-Object {
            -not (Test-Path -LiteralPath (Join-Path $packageDir $_) -PathType Leaf)
        })
        if ($stillMissingRuntimeFiles.Count -ne 0) {
            throw "MSVC runtime files are missing: $($stillMissingRuntimeFiles -join ', ')"
        }
    }

    foreach ($noticeFile in 'LICENSE', 'THIRD_PARTY_NOTICES.md') {
        Copy-Item -LiteralPath (Join-Path $root $noticeFile) -Destination $packageDir -Force
    }

    $licenseTargetDir = Join-Path $packageDir 'LICENSES'
    New-Item -ItemType Directory -Force -Path $licenseTargetDir | Out-Null
    foreach ($licenseName in 'GPL-3.0-only.txt', 'LGPL-3.0-only.txt') {
        Copy-Item -LiteralPath (Join-Path $root "LICENSES\$licenseName") `
                  -Destination $licenseTargetDir -Force
    }

    Write-Host "Package ready: $packageDir"
}
finally {
    Pop-Location
}
