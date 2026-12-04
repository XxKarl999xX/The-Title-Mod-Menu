param([ValidateSet('Release','Debug')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$cmake = Get-Command cmake.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -First 1
if (-not $cmake) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) {
            $candidate = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
            if (Test-Path -LiteralPath $candidate) { $cmake = $candidate }
        }
    }
}
if (-not $cmake) { throw 'Install CMake and Visual Studio C++ tools with a Windows SDK.' }
$build = Join-Path $projectRoot 'build'
& $cmake -S $projectRoot -B $build -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE) { throw 'Configure failed' }
& $cmake --build $build --config $Configuration -j 4
if ($LASTEXITCODE) { throw 'Build failed' }
$ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
& $ctest --test-dir $build -C $Configuration --output-on-failure
if ($LASTEXITCODE) { throw 'Tests failed' }
if ($Configuration -eq 'Release') {
    & (Join-Path $PSScriptRoot 'package.ps1') -Configuration $Configuration
} else {
    Write-Output 'Debug output is local only. Build Release to create shareable packages.'
}
