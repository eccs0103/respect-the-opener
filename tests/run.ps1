#Requires -Version 7
# Builds the mod the way Windhawk does, with warnings on, and runs the tests. Only Windhawk is needed.
param([switch] $Real)
$ErrorActionPreference = 'Stop'

$root = Split-Path $PSScriptRoot
$mod = Get-Item "$root\*.wh.cpp"
$build = New-Item -ItemType Directory -Force "$root\build"
$windhawk = "$env:ProgramFiles\Windhawk"
$engine = Get-ChildItem "$windhawk\Engine" -Directory | Sort-Object { [version] ($_.Name -replace '[^\d.].*') } | Select-Object -Last 1
$libraries = [regex]::Match((Get-Content $mod -Raw), '@compilerOptions (.+)').Groups[1].Value.Trim() -split ' '
$flags = '-std=c++23', '-DUNICODE', '-D_UNICODE', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', '-D_WIN32_IE=0x0A00', '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0', '-DWH_MOD', '-DWH_MOD_ID=L"tests"', '-DWH_MOD_VERSION=L"1"', '-include', 'windhawk_api.h'

$targets = @(
	@{ Name = 'mod-64.dll'; Source = $mod; Target = 'x86_64'; Bits = 64; Options = '-O2', '-shared', '-Wall', '-Wextra' }
	@{ Name = 'mod-32.dll'; Source = $mod; Target = 'i686'; Bits = 32; Options = '-O2', '-shared', '-Wall', '-Wextra' }
	@{ Name = 'tests.exe'; Source = "$PSScriptRoot\tests.cpp"; Target = 'x86_64'; Bits = 64; Options = '-O1', '-static', '-municode', '-Wl,-delayload,windhawk.dll' }
)
$results = $targets | ForEach-Object -Parallel {
	$output = & "$using:windhawk\Compiler\bin\clang++.exe" -target "$($_.Target)-w64-mingw32" @using:flags $_.Options -x c++ $_.Source -x none "$($using:engine.FullName)\$($_.Bits)\windhawk.lib" @using:libraries -o "$using:build\$($_.Name)" 2>&1
	@{ Name = $_.Name; Good = $LASTEXITCODE -eq 0; Output = $output }
}
$results | ForEach-Object { $_.Output }
$broken = $results | Where-Object { -not $_.Good }
if ($broken) { throw "Not built: $($broken.Name -join ', ')" }

# With "--type=" in its command the installed mod leaves a program alone, so the tests use only the code they were built from.
if ($Real) { & "$build\tests.exe" real | Out-Host } else { & "$build\tests.exe" run --type=test | Out-Host }
exit $LASTEXITCODE
