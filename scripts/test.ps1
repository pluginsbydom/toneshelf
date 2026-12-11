$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$workspaceRoot = Split-Path -Parent $projectRoot
$buildPath = Join-Path $projectRoot 'build-ninja'
if (-not (Test-Path -LiteralPath (Join-Path $buildPath 'CTestTestfile.cmake'))) { throw 'Run scripts/build.ps1 first.' }
$ctestCommand = Get-Command ctest -ErrorAction SilentlyContinue
$portableCtest = Join-Path $workspaceRoot '.tools\cmake-3.31.8-windows-x86_64\bin\ctest.exe'
$ctest = if ($ctestCommand) { $ctestCommand.Source } elseif (Test-Path -LiteralPath $portableCtest) { $portableCtest } else { throw 'ctest was not found.' }
& $ctest --test-dir $buildPath --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
