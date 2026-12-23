# Builds and runs the CopsCore tests. Does not need Unreal.
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$build = Join-Path $PSScriptRoot 'Tests\build'

& $cmake -S (Join-Path $PSScriptRoot 'Tests') -B $build -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $cmake --build $build --config Release --parallel
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& (Join-Path $build 'Release\CopsCoreTests.exe')
exit $LASTEXITCODE
