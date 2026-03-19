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

$tmpDir = Join-Path $repoRoot "tests\tmp\parser"
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null

$missingBrace = Join-Path $tmpDir "missing_brace.syn"
@'
if 1 {
  print "x"
'@ | Set-Content $missingBrace

$missingBraceOutput = Run-SynFail $missingBrace
Assert-Contains "missing-brace" $missingBraceOutput "Parser error: expected '}' after block at line 3, column 1."

$badCall = Join-Path $tmpDir "bad_call.syn"
@'
(1 + 2)(3)
'@ | Set-Content $badCall

$badCallOutput = Run-SynFail $badCall
Assert-Contains "bad-call" $badCallOutput "Parser error: can only call named functions."

$badMember = Join-Path $tmpDir "bad_member.syn"
@'
pessoa.123
'@ | Set-Content $badMember

$badMemberOutput = Run-SynFail $badMember
Assert-Contains "bad-member" $badMemberOutput "Parser error at line 1, column 8: expected member name after '.'."

Remove-Item $missingBrace,$badCall,$badMember -Force -ErrorAction SilentlyContinue

Write-Host "All parser tests passed."
