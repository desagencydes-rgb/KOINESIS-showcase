<#
.SYNOPSIS
    KOINESIS build for Windows PowerShell: the Makefile targets without make
    or a POSIX shell.

.DESCRIPTION
    Mirrors the Makefile: all, test, sanitize, smoke, baselines,
    pilot-default, experiments, demo, clean. The source list (SRC) and each
    test's link list (T_*) are read from the Makefile itself, so the two never
    drift apart. Several tests replace library functions with mocks, so each
    test is linked only against the modules its T_* line names.

    Needs a MinGW-w64 C compiler on PATH: gcc from WinLibs or MSYS2, or clang
    from llvm-mingw. `sanitize` needs clang from llvm-mingw, because MinGW gcc
    has no AddressSanitizer.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 test
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\windows\build.ps1 sanitize -CC clang
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('all', 'test', 'sanitize', 'smoke', 'baselines', 'pilot-default',
                 'experiments', 'demo', 'clean', 'help')]
    [string]$Target = 'all',

    # C compiler. Defaults to $env:CC, then gcc.
    [string]$CC = $(if ($env:CC) { $env:CC } else { 'gcc' }),

    # Optimisation for the koinesis executable (the Makefile's OPT).
    [string]$Opt = '-O2'
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$Build = 'build'
$Results = 'results'
$Bin = 'koinesis.exe'
$CStd = @('-std=c11')
$Warn = @('-Wall', '-Wextra', '-Wpedantic', '-Werror')
$Inc = @('-Iinclude')
$LdLibs = @('-lm')
$San = @('-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
         '-fno-sanitize-recover=undefined')

# --- Makefile variables -------------------------------------------------------

function Read-MakeVars {
    $vars = @{}
    $text = [IO.File]::ReadAllText((Join-Path $Root 'Makefile'))
    $text = $text -replace '\\\r?\n', ' '          # join continuation lines
    foreach ($line in $text -split '\r?\n') {
        if ($line -match '^\s*([A-Za-z_][A-Za-z0-9_]*)\s*:=\s*(.*)$') {
            $vars[$Matches[1]] = $Matches[2].Trim()
        }
    }
    return $vars
}

function Expand-MakeVar([hashtable]$Vars, [string]$Name) {
    if (-not $Vars.ContainsKey($Name)) { throw "Makefile defines no variable $Name" }
    $value = $Vars[$Name]
    while ($value -match '\$\(([A-Za-z_][A-Za-z0-9_]*)\)') {
        $inner = $Matches[1]
        $value = $value.Replace("`$($inner)", (Expand-MakeVar $Vars $inner))
    }
    return @($value -split '\s+' | Where-Object { $_ })
}

# --- helpers -------------------------------------------------------------------

function Invoke-Native([string]$Exe, [string[]]$Arguments) {
    Write-Host ("> {0} {1}" -f $Exe, ($Arguments -join ' '))
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe exited with code $LASTEXITCODE" }
}

# Runs a program with stdout sent to a file byte for byte. (Windows PowerShell's
# `>` would re-encode the output as UTF-16 with CRLF line endings.)
function Invoke-NativeToFile([string]$Exe, [string[]]$Arguments, [string]$OutFile) {
    Write-Host ("> {0} {1} > {2}" -f $Exe, ($Arguments -join ' '), $OutFile)
    $spArgs = @{ FilePath = $Exe; NoNewWindow = $true; Wait = $true; PassThru = $true
                 RedirectStandardOutput = $OutFile }
    if ($Arguments.Count -gt 0) { $spArgs.ArgumentList = $Arguments }
    $p = Start-Process @spArgs
    if ($p.ExitCode -ne 0) { throw "$Exe exited with code $($p.ExitCode)" }
}

function Assert-Compiler {
    if (-not (Get-Command $CC -ErrorAction SilentlyContinue)) {
        throw ("C compiler '$CC' not found on PATH. Install MinGW-w64, for example " +
               "'winget install BrechtSanders.WinLibs.POSIX.UCRT', then open a new terminal.")
    }
}

function New-Dir([string]$Path) {
    if (-not (Test-Path $Path)) { New-Item -ItemType Directory -Path $Path | Out-Null }
}

function Build-Koinesis([hashtable]$Vars) {
    Assert-Compiler
    $src = Expand-MakeVar $Vars 'SRC'
    Invoke-Native $CC ($CStd + $Warn + @($Opt) + $Inc + $src + $LdLibs + @('-o', $Bin))
}

function Invoke-Tests([hashtable]$Vars) {
    Assert-Compiler
    New-Dir $Build
    $tests = Expand-MakeVar $Vars 'TESTS'
    foreach ($t in $tests) {
        $exe = Join-Path $Build "test_$t.exe"
        $link = Expand-MakeVar $Vars "T_$t"
        Invoke-Native $CC ($CStd + $Warn + @('-O0', '-g') + $Inc + $link + $LdLibs + @('-o', $exe))
    }
    foreach ($t in $tests) {
        $exe = Join-Path $Build "test_$t.exe"
        Write-Host "== $exe"
        Invoke-Native ".\$exe" @()
    }
    Write-Host ("ALL {0} TEST PROGRAMS PASSED" -f $tests.Count)
}

function Invoke-Sanitize([hashtable]$Vars) {
    Assert-Compiler
    New-Dir $Build
    $tests = Expand-MakeVar $Vars 'TESTS'
    $src = Expand-MakeVar $Vars 'SRC'
    foreach ($t in $tests) {
        Write-Host "== asan+ubsan test_$t"
        $exe = Join-Path $Build "san_$t.exe"
        $link = Expand-MakeVar $Vars "T_$t"
        try {
            Invoke-Native $CC ($CStd + $Warn + $San + $Inc + $link + $LdLibs + @('-o', $exe))
        } catch {
            throw ("Sanitizer build failed with '$CC'. MinGW gcc has no AddressSanitizer; " +
                   "use clang from llvm-mingw: 'winget install MartinStorsjo.LLVM-MinGW.UCRT', " +
                   "then run this target with -CC clang.")
        }
        Invoke-NativeToFile ".\$exe" @() (Join-Path $Build "san_$t.log")
    }
    $k = Join-Path $Build 'koinesis_san.exe'
    Invoke-Native $CC ($CStd + $Warn + $San + $Inc + $src + $LdLibs + @('-o', $k))
    $b = $Build
    Invoke-Native ".\$k" @('--topology', 'restricted', '--train-noise', '0.10', '--seed', '7',
        '--generations', '25', '--log-every', '5', '--quiet', '--out', "$b\san_run.csv",
        '--detail', "$b\san_detail.csv")
    Invoke-NativeToFile ".\$k" @('--demo', '--generations', '20', '--games', '8') "$b\san_demo.log"
    Invoke-NativeToFile ".\$k" @('--baselines') "$b\san_baselines.log"
    Invoke-Native ".\$k" @('--topology', 'mixed', '--seed', '3', '--generations', '4',
        '--games', '4', '--quiet', '--save', "$b\san_pop.txt")
    Invoke-NativeToFile ".\$k" @('--inspect', "$b\san_pop.txt") "$b\san_inspect.log"
    New-Dir "$b\san_sweep"
    Invoke-Native ".\$k" @('--sweep', '--generations', '3', '--games', '4', '--log-every', '1',
        '--quiet', '--out-dir', "$b\san_sweep")
    Write-Host 'SANITIZER BUILDS AND RUNS CLEAN'
}

# --- targets -------------------------------------------------------------------

Push-Location $Root
try {
    $vars = Read-MakeVars
    switch ($Target) {
        'all' { Build-Koinesis $vars }
        'test' { Invoke-Tests $vars }
        'sanitize' { Invoke-Sanitize $vars }
        'smoke' {
            Build-Koinesis $vars
            Invoke-Native ".\$Bin" @('--topology', 'mixed', '--train-noise', '0.10', '--seed', '42',
                '--generations', '2', '--out', 'smoke.csv')
        }
        'baselines' {
            Build-Koinesis $vars
            New-Dir $Results
            Invoke-Native ".\$Bin" @('--baselines', '--seed', '42', '--out', "$Results\baselines.csv")
        }
        'pilot-default' {
            Build-Koinesis $vars
            New-Dir "$Results\protocol_default_g120"
            Invoke-Native ".\$Bin" @('--sweep', '--generations', '120', '--games', '32',
                '--log-every', '20', '--out-dir', "$Results\protocol_default_g120")
        }
        'experiments' {
            Build-Koinesis $vars
            New-Dir "$Results\main_g20000"
            Invoke-Native ".\$Bin" @('--sweep', '--generations', '20000', '--games', '64',
                '--log-every', '1000', '--out-dir', "$Results\main_g20000")
        }
        'demo' {
            Build-Koinesis $vars
            Invoke-Native ".\$Bin" @('--demo', '--topology', 'mixed', '--train-noise', '0.10',
                '--seed', '42', '--generations', '20000')
        }
        'clean' {
            foreach ($p in @($Build, $Bin, 'smoke.csv')) {
                if (Test-Path $p) { Remove-Item -Recurse -Force $p }
            }
        }
        'help' {
            Write-Host 'targets: all test sanitize smoke baselines pilot-default experiments demo clean'
            Write-Host 'options: -CC <compiler> (default gcc or $env:CC)   -Opt <flag> (default -O2)'
        }
    }
} finally {
    Pop-Location
}
