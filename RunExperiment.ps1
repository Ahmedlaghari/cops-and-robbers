# Runs the tests, then the police experiment. Results go to Experiments\Results.
param([int]$Games = 300)
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot 'RunTests.ps1')
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$results = Join-Path $PSScriptRoot 'Experiments\Results'
New-Item -ItemType Directory -Force $results | Out-Null
& (Join-Path $PSScriptRoot 'Tests\build\Release\Experiment.exe') $results $Games
exit $LASTEXITCODE
