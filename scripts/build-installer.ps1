[CmdletBinding()]
param(
    # Build a copy that installs into this folder without admin rights, for testing.
    [string]$TestRoot
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$installer = Join-Path $projectRoot 'installer'

$iscc = @(
    (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe'),
    'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup 6 was not found. Run: winget install JRSoftware.InnoSetup' }

& (Join-Path $PSScriptRoot 'build.ps1') -Configuration Release

# Every license the installer ships: ToneShelf's, JUCE's and those of the code JUCE bundles, and the font's.
$cache = Get-Content -LiteralPath (Join-Path $projectRoot 'build-ninja\CMakeCache.txt') -Raw
if ($cache -notmatch '(?m)^JUCE_SOURCE_DIR:STATIC=(.+)$') { throw 'JUCE was not found in the CMake cache.' }
$juce = $Matches[1].Trim()
$licenses = Join-Path $installer 'build\licenses'
if (Test-Path -LiteralPath $licenses) { Remove-Item -LiteralPath $licenses -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $licenses 'JUCE'), (Join-Path $licenses 'fonts') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $projectRoot 'LICENSE') -Destination (Join-Path $licenses 'LICENSE.txt')
Copy-Item -LiteralPath (Join-Path $installer 'AGPL-3.0.txt') -Destination $licenses
Copy-Item -LiteralPath (Join-Path $projectRoot 'assets\fonts\OFL.txt') -Destination (Join-Path $licenses 'fonts')
Copy-Item -LiteralPath (Join-Path $juce 'LICENSE.md'), (Join-Path $juce 'JUCE.spdx.json') -Destination (Join-Path $licenses 'JUCE')
$modules = Join-Path $juce 'modules'
Get-ChildItem -LiteralPath $modules -Recurse -File |
    Where-Object { $_.Name -match '^(licen[cs]e|copying|notice|authors)' -and $_.Extension -in '', '.txt', '.md' } |
    ForEach-Object {
        $name = $_.FullName.Substring($modules.Length + 1) -replace '[\\/]', '_'
        Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $licenses "JUCE\$name")
    }

$cmake = Get-Content -LiteralPath (Join-Path $projectRoot 'CMakeLists.txt') -Raw
if ($cmake -notmatch 'project\(ToneShelf VERSION (\d+\.\d+\.\d+)') { throw 'No version in CMakeLists.txt.' }
$arguments = @('/Qp', "/DAppVersion=$($Matches[1])")
if ($TestRoot) { $arguments += "/DTestRoot=$TestRoot" }
& $iscc @arguments (Join-Path $installer 'toneshelf.iss')
if ($LASTEXITCODE -ne 0) { throw 'The installer failed to build.' }

Get-ChildItem -LiteralPath (Join-Path $installer 'build\out') -Filter *.exe | ForEach-Object {
    Write-Host ("{0}  {1:N1} MB  SHA256 {2}" -f $_.FullName, ($_.Length / 1MB), (Get-FileHash -LiteralPath $_.FullName).Hash)
}
