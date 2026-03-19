$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$binary = Join-Path $repoRoot "build\Debug\syn.exe"

if (-not (Test-Path $binary)) {
    throw "Binary not found: $binary"
}

function Run-SynFail {
    param([string]$ScriptPath)

    $output = & $binary run $ScriptPath 2>&1
    if ($LASTEXITCODE -eq 0) {
        throw "Expected failure for '$ScriptPath' but command succeeded.`n$output"
    }

    return (($output | Out-String).TrimEnd() -replace "`r", "")
}

function Assert-Contains {
    param([string]$Name, [string]$Actual, [string]$Pattern)

    if ($Actual -notmatch [regex]::Escape($Pattern)) {
        throw "Test '$Name' failed.`nPattern:`n$Pattern`nActual:`n$Actual"
    }
}

$tmpDir = Join-Path $repoRoot "tests\tmp\runtime"
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null

$typeError = Join-Path $tmpDir "type_error.syn"
@'
print {} % 2
'@ | Set-Content $typeError

$typeErrorOutput = Run-SynFail $typeError
Assert-Contains "type-error" $typeErrorOutput "Runtime error at line 1, column 12: expected a number, got object."

$breakError = Join-Path $tmpDir "break_error.syn"
@'
break
'@ | Set-Content $breakError

$breakErrorOutput = Run-SynFail $breakError
Assert-Contains "break-error" $breakErrorOutput "Runtime error at line 1, column 1: 'break' used outside a loop."

$undefinedVariable = Join-Path $tmpDir "undefined_variable.syn"
@'
print nome
'@ | Set-Content $undefinedVariable

$undefinedVariableOutput = Run-SynFail $undefinedVariable
Assert-Contains "undefined-variable" $undefinedVariableOutput "Runtime error at line 1, column 7: undefined variable 'nome'."

Remove-Item $typeError,$breakError,$undefinedVariable -Force -ErrorAction SilentlyContinue

Write-Host "All runtime tests passed."
