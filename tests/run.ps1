<#
.SYNOPSIS
    Runs the Venera compiler test suite.

.DESCRIPTION
    Every .vna file under tests/ is a test. Its leading comment lines say what must happen:

        // expect: exit 7               compiles, and the program exits with 7
        // expect: stdout "Hi!\n"       compiles, and the program prints exactly this (\n \t \\ \" escapes)
        // expect: error E3010          compilation fails and reports E3010
        // expect: warning W3000        compiles, and reports W3000
        // expect: trap T0001           compiles, and the program aborts with T0001 on stderr

    A test can have several expect lines (for example exit and stdout, or two errors).

.PARAMETER Compiler
    Path to venera.exe. Defaults to the most recently built out/build/*/bin/venera.exe.

.PARAMETER Filter
    Only run tests whose path relative to tests/ matches this wildcard, e.g. "errors/*" or "*if*".

.PARAMETER ShowAll
    Print passing tests too, not just failures.

.EXAMPLE
    ./tests/run.ps1
    ./tests/run.ps1 -Filter "errors/*" -ShowAll
#>
param(
    [string]$Compiler,
    [string]$Filter = "*",
    [switch]$ShowAll,
    [int]$TimeoutSeconds = 10
)

$ErrorActionPreference = "Stop"
$testsRoot = $PSScriptRoot
$repoRoot = Split-Path $testsRoot -Parent

if (-not $Compiler) {
    $candidate = Get-ChildItem (Join-Path $repoRoot "out/build/*/bin/venera.exe") -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $candidate) {
        Write-Host "Could not find venera.exe under out/build. Build the compiler first, or pass -Compiler." -ForegroundColor Red
        exit 2
    }
    $Compiler = $candidate.FullName
}
$Compiler = (Resolve-Path $Compiler).Path

# Runs a process, capturing stdout/stderr, killing it after the timeout.
function Invoke-Process([string]$FilePath, [string[]]$Arguments, [int]$TimeoutMs) {
    $psi = [System.Diagnostics.ProcessStartInfo]::new($FilePath)
    foreach ($a in $Arguments) { $psi.ArgumentList.Add($a) }
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true

    $process = [System.Diagnostics.Process]::Start($psi)
    # Read both streams asynchronously so a full pipe buffer can't deadlock the child
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()

    $timedOut = -not $process.WaitForExit($TimeoutMs)
    if ($timedOut) { $process.Kill($true); $process.WaitForExit() }

    [pscustomobject]@{
        ExitCode = $process.ExitCode
        StdOut   = $stdout.Result
        StdErr   = $stderr.Result
        TimedOut = $timedOut
    }
}

function Remove-Ansi([string]$text) { $text -replace "`e\[[0-9;]*m", "" }

function ConvertFrom-Escapes([string]$text) {
    $text -replace '\\n', "`n" -replace '\\t', "`t" -replace '\\"', '"' -replace '\\\\', '\'
}

# Reads the "// expect:" lines at the top of a test file.
function Get-Expectations([string]$path) {
    $expect = [ordered]@{ Exit = $null; StdOut = $null; Errors = @(); Warnings = @(); Traps = @() }
    $found = $false

    foreach ($line in Get-Content $path) {
        if ($line -notmatch '^\s*//\s*expect:\s*(\w+)\s*(.*?)\s*$') {
            if ($line.Trim() -eq "" -or $line.TrimStart().StartsWith("//")) { continue }
            break   # expectations must come before the code
        }
        $found = $true
        $kind = $Matches[1]; $value = $Matches[2]
        switch ($kind) {
            "exit"    { $expect.Exit = [int]$value }
            "stdout"  { $expect.StdOut = ConvertFrom-Escapes ($value -replace '^"(.*)"$', '$1') }
            "error"   { $expect.Errors += $value }
            "warning" { $expect.Warnings += $value }
            "trap"    { $expect.Traps += $value }
            default   { throw "Unknown expectation '$kind' in $path" }
        }
    }

    if (-not $found) { throw "No '// expect:' line in $path" }
    return $expect
}

$tests = Get-ChildItem $testsRoot -Filter *.vna -Recurse |
    Where-Object { $_.FullName.Substring($testsRoot.Length + 1).Replace('\', '/') -like $Filter } |
    Sort-Object FullName

$workDir = Join-Path ([System.IO.Path]::GetTempPath()) ("venera-tests-" + [guid]::NewGuid().ToString("N").Substring(0, 8))
New-Item -ItemType Directory $workDir | Out-Null

Write-Host "Compiler: $Compiler" -ForegroundColor DarkGray
$passed = 0
$testIndex = 0
$failures = @()
$timeoutMs = $TimeoutSeconds * 1000

foreach ($test in $tests) {
    $name = $test.FullName.Substring($testsRoot.Length + 1).Replace('\', '/')
    $problems = @()

    try {
        $expect = Get-Expectations $test.FullName
        $testIndex++
        $exe = Join-Path $workDir ("{0}-{1}.exe" -f [System.IO.Path]::GetFileNameWithoutExtension($test.Name), $testIndex)

        $compile = Invoke-Process $Compiler @($test.FullName, "-o", $exe) $timeoutMs
        $compileOutput = Remove-Ansi ($compile.StdOut + $compile.StdErr)
        $expectsFailure = $expect.Errors.Count -gt 0

        if ($compile.TimedOut) { $problems += "compiler timed out" }
        elseif ($expectsFailure) {
            if ($compile.ExitCode -eq 0) { $problems += "compiled successfully, but expected errors $($expect.Errors -join ', ')" }
            foreach ($code in $expect.Errors) {
                if ($compileOutput -notmatch "\b$code\b") { $problems += "expected error $code was not reported" }
            }
        }
        elseif ($compile.ExitCode -ne 0) {
            $problems += "compilation failed (exit $($compile.ExitCode))"
        }

        foreach ($code in $expect.Warnings) {
            if ($compileOutput -notmatch "\b$code\b") { $problems += "expected warning $code was not reported" }
        }

        $runs = $null -ne $expect.Exit -or $null -ne $expect.StdOut -or $expect.Traps.Count -gt 0
        if ($runs -and $problems.Count -eq 0) {
            $run = Invoke-Process $exe @() $timeoutMs
            if ($run.TimedOut) { $problems += "program timed out after $TimeoutSeconds s" }
            else {
                if ($null -ne $expect.Exit -and $run.ExitCode -ne $expect.Exit) {
                    $problems += "exit code $($run.ExitCode), expected $($expect.Exit)"
                }
                if ($null -ne $expect.StdOut) {
                    $actual = $run.StdOut -replace "`r`n", "`n"
                    if ($actual -cne $expect.StdOut) {
                        $problems += "stdout was '$($actual -replace "`n", '\n')', expected '$($expect.StdOut -replace "`n", '\n')'"
                    }
                }
                foreach ($code in $expect.Traps) {
                    if ($run.ExitCode -eq 0) { $problems += "program exited normally, expected trap $code" }
                    if ($run.StdErr -notmatch "\b$code\b") { $problems += "stderr does not contain trap $code" }
                }
            }
        }
    }
    catch {
        $problems += $_.Exception.Message
    }

    if ($problems.Count -eq 0) {
        $passed++
        if ($ShowAll) { Write-Host "PASS $name" -ForegroundColor Green }
    }
    else {
        $failures += $name
        Write-Host "FAIL $name" -ForegroundColor Red
        foreach ($p in $problems) { Write-Host "     $p" -ForegroundColor Red }
        if ($compileOutput) {
            Write-Host ($compileOutput.TrimEnd() -replace '(?m)^', '     | ') -ForegroundColor DarkGray
        }
    }
    $compileOutput = $null
}

Remove-Item -Recurse -Force $workDir -ErrorAction SilentlyContinue

Write-Host ""
if ($failures.Count -eq 0) {
    Write-Host "All $passed tests passed" -ForegroundColor Green
    exit 0
}
Write-Host "$($failures.Count) of $($tests.Count) tests failed" -ForegroundColor Red
exit 1
