# Mutation test: shows that the tests can actually find errors.
# One deliberate error at a time is put in a COPY of a source file (src/ is not changed),
# the matching test program is built with the copy, and it must FAIL ("killed").
# Run:  powershell -ExecutionPolicy Bypass -File test\mutation_test.ps1

$ErrorActionPreference = 'Stop'
$TestDir    = $PSScriptRoot
$ProjectDir = Split-Path $TestDir -Parent
$WorkDir    = Join-Path $TestDir 'build\mutants'
$ResultDir  = Join-Path $TestDir 'results'
New-Item -ItemType Directory -Force $WorkDir, $ResultDir | Out-Null

$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$VsPath  = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$VcVars  = Join-Path $VsPath 'VC\Auxiliary\Build\vcvars64.bat'
$Common  = '/nologo /std:c11 /W0 /O2 /D_CRT_SECURE_NO_WARNINGS ' +
           "/I`"$TestDir\stubs`" /I`"$ProjectDir\include`" /I`"$TestDir`""

$Mutants = @(
    @{ Id='M01'; File='ringbuffer.c'; Find='if (NextHead == Buffer->Tail)'; Replace='if (0)'; What='Put: ingen kontrol af fuld buffer (Head overhaler Tail)' }
    @{ Id='M02'; File='ringbuffer.c'; Find='(uint8_t)((Head + 1) & RINGBUFFER_MASK)'; Replace='(uint8_t)((Head + 1) % (RINGBUFFER_SIZE + 1))'; What='Put: forkert wrap af Head' }
    @{ Id='M03'; File='ringbuffer.c'; Find='if (Tail == Buffer->Head)'; Replace='if (Tail == Buffer->Head && 0)'; What='Get: laeser fra tom buffer' }
    @{ Id='M04'; File='ringbuffer.c'; Find='return (uint8_t)((Buffer->Head - Buffer->Tail) & RINGBUFFER_MASK);'; Replace='return (uint8_t)(Buffer->Head - Buffer->Tail);'; What='Count: mangler maske ved wrap' }
    @{ Id='M05'; File='ringbuffer.c'; Find='Buffer->Tail = Buffer->Head;'; Replace='Buffer->Head = Buffer->Tail;'; What='Flush: flytter Head (producerens) i stedet for Tail' }
    @{ Id='M06'; File='ringbuffer.c'; Find='(uint8_t)(Head - Count + i)'; Replace='(uint8_t)(Head - Count + i + 1)'; What='GetLatest: off-by-one' }
    @{ Id='M07'; File='ringbuffer.c'; Find="    Buffer->Data[Head] = Value;`n    Buffer->Head = NextHead;"; Replace="    Buffer->Head = NextHead;`n    Buffer->Data[Head] = Value;"; What='Put: Head flyttes FOER data skrives (race mod forbrugeren)' }
    @{ Id='M08'; File='buffer_protocol.c'; Find='if (HasExpectedByte && ReceivedByte != ExpectedByte)'; Replace='if (ReceivedByte != ExpectedByte)'; What='Kontroltegn tjekkes ogsaa for foerste byte' }
    @{ Id='M09'; File='buffer_protocol.c'; Find='if (HasExpectedByte && ReceivedByte != ExpectedByte)'; Replace='if (1)'; What="Kontroltegn ('_' '-' ':') tolkes altid som kontrol, ogsaa naar de er data" }
    @{ Id='M10'; File='buffer_protocol.c'; Find='";%u;"'; Replace='";%u"'; What='Overrun-rapport mangler afsluttende semikolon' }
    @{ Id='M11'; File='buffer_protocol.c'; Find='!ResetRequest && RingBuffer_Get'; Replace='RingBuffer_Get'; What='Ekko-loekken stopper ikke ved reset' }
    @{ Id='M12'; File='buffer_protocol.c'; Find="        SyncErrorCount++;`n"; Replace=''; What='SYNC-taelleren taelles ikke op' }
    @{ Id='M13'; File='buffer_protocol.c'; Find='        RingBuffer_Flush(&RxBuffer);'; Replace=''; What='Reset smider ikke ventende bytes vaek' }
    @{ Id='M14'; File='buffer_protocol.c'; Find='Uart0_PutString(":" USER_NAME ":");'; Replace='Uart0_PutString(USER_NAME);'; What='Navn sendes uden koloner' }
    @{ Id='M15'; File='runtime_storage.c'; Find='Slot.Minutes == (uint32_t)~Slot.MinutesInverted && '; Replace=''; What='EEPROM: kontrolvaerdien tjekkes ikke' }
    @{ Id='M16'; File='runtime_storage.c'; Find='(Minutes % RUNTIME_SLOT_COUNT)'; Replace='(0)'; What='EEPROM: ingen wear-leveling' }
    @{ Id='M17'; File='external_interrupt.c'; Find='< BUTTON_DEBOUNCE_MS'; Replace='< 0'; What='Knap: ingen debounce' }
    @{ Id='M18'; File='external_interrupt.c'; Find='SelectEdge(1);'; Replace='SelectEdge(0);'; What='Knap: skifter ikke til stigende flanke' }
)

$TestFor = @{
    'ringbuffer.c'         = @{ Test='test_ringbuffer.c';         Other=@() }
    'buffer_protocol.c'    = @{ Test='test_buffer_protocol.c';    Other=@('test\test_stubs.c', 'src\ringbuffer.c') }
    'runtime_storage.c'    = @{ Test='test_runtime_storage.c';    Other=@('test\test_stubs.c') }
    'external_interrupt.c' = @{ Test='test_button_timer.c';       Other=@('test\test_stubs.c', 'src\timer.c') }
}

$Lines = @('| ID | Fejl indfoert | Fil | Resultat | Test der fangede den |', '|---|---|---|---|---|')
$Killed = 0
foreach ($M in $Mutants) {
    $Source = Get-Content -Raw (Join-Path $ProjectDir "src\$($M.File)")
    if (-not $Source.Contains($M.Find)) { throw "$($M.Id): text not found in $($M.File)" }
    $Mutated = $Source.Replace($M.Find, $M.Replace)
    $MutFile = Join-Path $WorkDir "$($M.Id)_$($M.File)"
    [IO.File]::WriteAllText($MutFile, $Mutated)

    $T = $TestFor[$M.File]
    $Sources = @("`"$TestDir\$($T.Test)`"", "`"$MutFile`"") + ($T.Other | ForEach-Object { "`"$ProjectDir\$_`"" })
    $Exe = Join-Path $WorkDir "$($M.Id).exe"
    cmd /c "set `"PATH=%PATH%;$(Split-Path $VsWhere)`" && `"$VcVars`" >nul && cl $Common $($Sources -join ' ') /Fe`"$Exe`" /Fo`"$WorkDir\\`" >nul" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "$($M.Id): build failed" }

    # Run with a timeout: some errors make a test hang (e.g. the thread test never finishes)
    $OutFile = Join-Path $WorkDir "$($M.Id).txt"
    $Proc = Start-Process -FilePath $Exe -RedirectStandardOutput $OutFile -NoNewWindow -PassThru
    $Handle = $Proc.Handle   # Keeps the exit code available after the process ends
    $TimedOut = -not $Proc.WaitForExit(60000)
    if ($TimedOut) { $Proc.Kill(); $Proc.WaitForExit() }
    $Output = Get-Content $OutFile -ErrorAction SilentlyContinue
    $Failing = ($Output | Select-String '^\[FAIL\]\s+(\S+)' | ForEach-Object { $_.Matches[0].Groups[1].Value }) -join ', '
    if ($TimedOut) {
        $Last = ($Output | Select-String '^\[(PASS|FAIL)\]\s+(\S+)' | Select-Object -Last 1)
        $After = if ($Last) { " efter $($Last.Matches[0].Groups[2].Value)" } else { '' }
        $Failing = ($Failing, "haenger$After (timeout 60 s)" | Where-Object { $_ }) -join ', '
        $Result = 'Fanget'; $Killed++
    }
    elseif ($Proc.ExitCode -ne 0) { $Result = 'Fanget'; $Killed++ } else { $Result = '**IKKE fanget**' }
    $Line = "| $($M.Id) | $($M.What) | $($M.File) | $Result | $Failing |"
    Write-Host $Line
    $Lines += $Line
}
$Lines += ''
$Lines += "$Killed af $($Mutants.Count) indfoerte fejl blev fanget af testene."
$Lines | Set-Content -Encoding utf8 (Join-Path $ResultDir 'mutation_test.txt')
Write-Host "`n$Killed of $($Mutants.Count) mutants killed"
