[CmdletBinding()]
param(
    [string]$QtPrefix = 'C:\Qt\6.12.0\mingw_64',
    [string]$MinGw = '',
    [string]$BuildDirectory = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$qtRoot = Split-Path -Parent (Split-Path -Parent $QtPrefix)
$tools = Join-Path $qtRoot 'Tools'
if (!$MinGw) { $MinGw = Join-Path $tools 'mingw1310_64' }
if (!$BuildDirectory) { $BuildDirectory = Join-Path $root 'build-windows' }

function Invoke-Checked {
    param([string]$File, [string[]]$Arguments)
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$File exited with code $LASTEXITCODE" }
}

$previousPath = $env:Path
try {
    $env:Path = (@(
        (Join-Path $QtPrefix 'bin')
        (Join-Path $MinGw 'bin')
        (Join-Path $tools 'Ninja')
        (Join-Path $tools 'CMake_64\bin')
        $previousPath
    ) -join ';')
    $prefix = Join-Path $root 'dist\windows'
    Invoke-Checked cmake @('-S', $root, '-B', $BuildDirectory, '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_PREFIX_PATH=$QtPrefix")
    Invoke-Checked cmake @('--build', $BuildDirectory, '--parallel', '4')
    Invoke-Checked ctest @('--test-dir', $BuildDirectory, '--output-on-failure')
    Invoke-Checked cmake @('--install', $BuildDirectory, '--prefix', $prefix)
    if (!(Test-Path (Join-Path $prefix 'bin\BookCatalog.exe')) -or
        !(Test-Path (Join-Path $prefix 'plugins\sqldrivers\qsqlite.dll'))) {
        throw 'Windows distribution is missing BookCatalog.exe or the Qt SQLite driver.'
    }
    Write-Output "Run: $prefix\bin\BookCatalog.exe"
} finally {
    $env:Path = $previousPath
}