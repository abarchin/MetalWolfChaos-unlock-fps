# SPDX-License-Identifier: GPL-3.0-only
[CmdletBinding()]
param([switch]$FetchSdk)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
# Sources live in source/. The repository root is the drop-in package: the
# finished dinput8.dll is copied there next to the ini.
$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo 'build'
$sdk = Join-Path $build 'sdk'
$bin = Join-Path $build 'bin'
$null = New-Item -ItemType Directory -Force -Path $bin
$msvc = $env:VCToolsInstallDir
if (!$msvc) {
    $locator = Join-Path $([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path -LiteralPath $locator)) { throw 'Install Visual Studio 2022 C++ tools for x86/x64.' }
    $vs = & $locator -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'MSVC x86/x64 tools not found.' }
    $version = (Get-Content -LiteralPath (Join-Path $vs 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -Raw).Trim()
    $msvc = Join-Path $vs "VC\Tools\MSVC\$version"
}
$compiler = Join-Path $msvc 'bin\Hostx64\x86\cl.exe'
if (!(Test-Path -LiteralPath $compiler)) { throw "x86 compiler not found at $compiler" }

# Prefer the installed SDK. On a compiler-only installation, use the headers
# and x86 libraries from the Microsoft SDK NuGet packages inside build/.
$roots = @($env:WindowsSdkDir, (Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Windows Kits\10'))
$include = $null
foreach ($root in $roots) {
    if (!$root -or !(Test-Path -LiteralPath "$root\Include")) { continue }
    foreach ($v in (Get-ChildItem -LiteralPath "$root\Include" -Directory | Sort-Object Name -Descending)) {
        if ((Test-Path -LiteralPath "$($v.FullName)\um\Windows.h") -and
            (Test-Path -LiteralPath "$root\Lib\$($v.Name)\um\x86\kernel32.lib") -and
            (Test-Path -LiteralPath "$root\Lib\$($v.Name)\ucrt\x86\libucrt.lib")) {
            $include = $v.FullName
            $lib = "$root\Lib\$($v.Name)"
            break
        }
    }
    if ($include) { break }
}
if (!$include) {
    $include = "$sdk\c\Include\10.0.26100.0"
    $lib = "$sdk\c"
    if ($FetchSdk) {
        $null = New-Item -ItemType Directory -Force -Path $sdk
        $version = '10.0.26100.4654'
        $packages = [ordered]@{
            'microsoft.windows.sdk.cpp' = 'F402D68E97814BB8FD9CAA404C7FEA3824B2FFC11AACE87A96477BF4C0A2D54CD03E0A91291E33D8469CBF89EED106BA70919D50C163C9164ABA107785EF7384'
            'microsoft.windows.sdk.cpp.x86' = '04328810D0C0DD88476666B8029883E7638FF06485A8B47E0C3EEABC9B4E5E340FDEB31C49C6D7C4C356F9F93F58ADF1D9D81F79AC31CD110DFA29D75F66F304'
        }
        foreach ($id in $packages.Keys) {
            $packageName = "$id.$version.nupkg"
            $file = Join-Path $sdk $packageName
            if (!(Test-Path -LiteralPath $file)) {
                & curl.exe --fail --show-error --location --retry 2 -o $file "https://api.nuget.org/v3-flatcontainer/$id/$version/$packageName"
                if ($LASTEXITCODE) { throw "Could not download $id." }
            }
            if ((Get-FileHash -LiteralPath $file -Algorithm SHA512).Hash -ne $packages[$id]) {
                throw "Unexpected checksum for $file. Refusing to extract it."
            }
            if ($id.EndsWith('.x86')) {
                & tar.exe -xf $file -C $sdk 'c/um/x86' 'c/ucrt/x86'
            } else {
                & tar.exe -xf $file -C $sdk 'c/Include/10.0.26100.0'
            }
            if ($LASTEXITCODE) { throw "Could not extract $id." }
        }
    }
    if (!(Test-Path -LiteralPath "$include\um\Windows.h") -or !(Test-Path -LiteralPath "$lib\um\x86\kernel32.lib")) {
        throw 'Install the Windows SDK or run .\source\build.ps1 -FetchSdk for a project-local copy.'
    }
}

$flags = @('/nologo', '/std:c++17', '/permissive-', '/W4', '/WX', '/O2', '/MT', '/EHsc', '/utf-8',
           '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX', '/DUNICODE', '/D_UNICODE', '/D_WIN32_WINNT=0x0601',
           "/I$PSScriptRoot\src", "/I$msvc\include", "/I$include\ucrt", "/I$include\shared", "/I$include\um")
$link = @('/NOLOGO', '/MACHINE:X86', '/DYNAMICBASE', '/NXCOMPAT', '/OPT:REF', '/OPT:ICF',
          "/LIBPATH:$msvc\lib\x86", "/LIBPATH:$lib\um\x86", "/LIBPATH:$lib\ucrt\x86")
Push-Location -LiteralPath $bin
try {
    & $compiler @flags "$PSScriptRoot\tests\timing.cpp" '/Fe:timing-tests.exe' /link @link
    if ($LASTEXITCODE) { throw 'Timing test build failed.' }
    & .\timing-tests.exe
    if ($LASTEXITCODE) { throw 'Timing tests failed.' }
    & $compiler @flags "$PSScriptRoot\tests\interpolation.cpp" '/Fe:interpolation-tests.exe' /link @link
    if ($LASTEXITCODE) { throw 'Interpolation test build failed.' }
    & .\interpolation-tests.exe
    if ($LASTEXITCODE) { throw 'Interpolation tests failed.' }
    & $compiler @flags /LD "$PSScriptRoot\src\dinput8.cpp" "$PSScriptRoot\src\mod.cpp" "$PSScriptRoot\src\menu.cpp" '/Fe:dinput8.dll' /link @link "/DEF:$PSScriptRoot\src\dinput8.def" 'user32.lib' 'bcrypt.lib' 'winmm.lib'
    if ($LASTEXITCODE) { throw 'Mod build failed.' }
    Copy-Item -LiteralPath (Join-Path $bin 'dinput8.dll') -Destination (Join-Path $repo 'dinput8.dll') -Force
    Write-Output "Built $repo\dinput8.dll"
} finally {
    Pop-Location
}
