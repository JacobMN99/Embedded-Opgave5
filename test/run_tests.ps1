# Builds and runs the PC tests with MSVC (Visual Studio Build Tools).
# The modules in ../src are compiled UNCHANGED; only <avr/...> and UART0 are replaced by stubs.
# Run from any folder:  powershell -ExecutionPolicy Bypass -File test\run_tests.ps1
# The output of every test program is saved in test\results\<name>.txt

$ErrorActionPreference = 'Stop'
$TestDir    = $PSScriptRoot
$ProjectDir = Split-Path $TestDir -Parent
$BuildDir   = Join-Path $TestDir 'build'
$ResultDir  = Join-Path $TestDir 'results'
New-Item -ItemType Directory -Force $BuildDir, $ResultDir | Out-Null

# Find vcvars64.bat via vswhere
$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$VsPath  = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $VsPath) { throw 'MSVC (Visual Studio C++ Build Tools) was not found' }
$VcVars = Join-Path $VsPath 'VC\Auxiliary\Build\vcvars64.bat'

# /wd5105: warning inside the Windows SDK headers (winbase.h), not in the project code
$Common = '/nologo /std:c11 /W4 /wd4127 /wd5105 /O2 /D_CRT_SECURE_NO_WARNINGS ' +
          "/I`"$TestDir\stubs`" /I`"$ProjectDir\include`" /I`"$TestDir`""

$Tests = [ordered]@{
    'test_ringbuffer'         = @('test\test_ringbuffer.c', 'src\ringbuffer.c')
    'test_buffer_protocol'    = @('test\test_buffer_protocol.c', 'test\test_stubs.c', 'src\buffer_protocol.c', 'src\ringbuffer.c')
    'test_runtime_storage'    = @('test\test_runtime_storage.c', 'test\test_stubs.c', 'src\runtime_storage.c')
    'test_button_timer'       = @('test\test_button_timer.c', 'test\test_stubs.c', 'src\external_interrupt.c', 'src\timer.c')
    'sim_timing'              = @('test\sim_timing.c', 'test\test_stubs.c', 'src\buffer_protocol.c', 'src\ringbuffer.c')
}

$Failed = 0
foreach ($Name in $Tests.Keys) {
    $Sources = ($Tests[$Name] | ForEach-Object { "`"$ProjectDir\$_`"" }) -join ' '
    $Exe = Join-Path $BuildDir "$Name.exe"
    $Cmd = "set `"PATH=%PATH%;$(Split-Path $VsWhere)`" && `"$VcVars`" >nul && cl $Common $Sources /Fe`"$Exe`" /Fo`"$BuildDir\\`" /link /nologo"
    Write-Host "--- Building $Name" -ForegroundColor Cyan
    cmd /c $Cmd | Where-Object { $_ -notmatch '^\s*\S+\.c\s*$' }
    if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED: $Name" -ForegroundColor Red; $Failed++; continue }

    Write-Host "--- Running $Name" -ForegroundColor Cyan
    $Output = & $Exe
    $Code = $LASTEXITCODE
    $Output | Set-Content -Encoding utf8 (Join-Path $ResultDir "$Name.txt")
    $Output | ForEach-Object { Write-Host $_ }
    if ($Code -ne 0) { $Failed++ }
}

Write-Host ''
if ($Failed -eq 0) { Write-Host 'ALL TEST PROGRAMS PASSED' -ForegroundColor Green } else { Write-Host "$Failed TEST PROGRAM(S) FAILED" -ForegroundColor Red }
exit $Failed
