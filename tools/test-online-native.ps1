# Compile and run every online-native/tests/*.test.cpp with the MSVC toolchain.
param(
    [string]$ShviInclude = $env:SHVI_INCLUDE
)
$ErrorActionPreference = 'Stop'
$launcher = Split-Path -Parent $PSScriptRoot
$source = Join-Path $launcher 'online-native'
if (-not $ShviInclude) {
    $localInclude = Join-Path $launcher 'shvi-sdk\restored\include'
    if (Test-Path -LiteralPath (Join-Path $localInclude 'shvi\natives_full.hpp')) { $ShviInclude = $localInclude }
}
$tests = @(Get-ChildItem -LiteralPath (Join-Path $source 'tests') -Filter '*.test.cpp' -File | Sort-Object Name)
if (-not $tests) { throw 'No online-native tests found.' }

$programFilesX86 = [Environment]::GetFolderPath('ProgramFilesX86')
$vswhere = Join-Path $programFilesX86 'Microsoft Visual Studio/Installer/vswhere.exe'
$visualStudio = @(& $vswhere -all -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath) |
    Where-Object { Test-Path -LiteralPath (Join-Path $_ 'VC/Auxiliary/Build/vcvars64.bat') } |
    Select-Object -First 1
if (-not $visualStudio) { throw 'Running online-native tests requires the Visual Studio C++ build tools.' }
$compilerSetup = Join-Path $visualStudio 'VC/Auxiliary/Build/vcvars64.bat'
$compilerEnvironment = & cmd.exe /d /c ('call "{0}" >nul && set' -f $compilerSetup)
if ($LASTEXITCODE -ne 0) { throw 'Could not initialize the Visual Studio x64 build tools.' }
foreach ($line in $compilerEnvironment) {
    if ($line -match '^(PATH|INCLUDE|LIB|LIBPATH)=(.*)$') {
        [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}

$output = Join-Path ([IO.Path]::GetTempPath()) ('6gta-online-native-tests-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $output | Out-Null
$world = @'
#pragma once
namespace online::worldConfig {
enum class Effect { normal, snow, snowCover, zombie };
struct Weather { const char* type; const char* label; unsigned group; Effect effect; };
inline constexpr Weather weather[] = { {"clear", "Clear", 0, Effect::normal} };
inline constexpr const char* weatherGroups[] = { "Clear" };
inline constexpr unsigned timeHours[] = { 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23 };
}
'@
Set-Content -LiteralPath (Join-Path $output 'world-settings.inc') -Value $world -Encoding utf8

$failed = New-Object System.Collections.Generic.List[string]
$passed = 0
$extraIncludes = @()
if ($ShviInclude) {
    if (-not (Test-Path -LiteralPath (Join-Path $ShviInclude 'shvi/natives_full.hpp'))) {
        throw "SHVI include directory not found: $ShviInclude"
    }
    $extraIncludes = @("/I$ShviInclude")
}
Push-Location -LiteralPath $output
try {
    foreach ($test in $tests) {
        $name = $test.BaseName
        $exe = Join-Path $output ($name + '.exe')
        $sources = @($test.FullName)
        $libraries = @()
        if ($test.Name -eq 'crowd-bridge.test.cpp') {
            $sources += Join-Path $source 'local-bridge.cpp'
            $libraries = @('ws2_32.lib', 'user32.lib', 'bcrypt.lib')
        }
        & cl.exe /nologo /W0 /std:c++17 /EHsc /MT /utf-8 /O2 "/I$output" "/I$source" @extraIncludes @sources "/Fe:$exe" /link @libraries
        if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $($test.Name)" }
        & $exe
        if ($LASTEXITCODE -ne 0) {
            $failed.Add($name)
            Write-Output "FAIL $name (exit $LASTEXITCODE)"
        } else {
            $passed += 1
            Write-Output "PASS $name"
        }
    }
} finally {
    Pop-Location
    Remove-Item -LiteralPath $output -Recurse -Force -ErrorAction SilentlyContinue
}
if ($failed.Count) { throw ('Native tests failed: ' + ($failed -join ', ')) }
Write-Output "online-native: $passed/$($tests.Count) tests passed"
