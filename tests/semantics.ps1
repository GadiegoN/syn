$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$binary = Join-Path $repoRoot "build\Debug\syn.exe"

if (-not (Test-Path $binary)) {
    throw "Binary not found: $binary"
}

function Run-SynOk {
    param([string]$ScriptPath, [string[]]$ScriptArgs = @())

    $output = & $binary run $ScriptPath @ScriptArgs 2>&1
    if ($LASTEXITCODE -ne 0) {
        throw "syn failed for '$ScriptPath':`n$output"
    }

    return (($output | Out-String).TrimEnd() -replace "`r", "")
}

function Run-SynFail {
    param([string]$ScriptPath)

    $output = & $binary run $ScriptPath 2>&1
    if ($LASTEXITCODE -eq 0) {
        throw "Expected failure for '$ScriptPath' but command succeeded.`n$output"
    }

    return (($output | Out-String).TrimEnd() -replace "`r", "")
}

function Assert-Equal {
    param([string]$Name, [string]$Actual, [string]$Expected)

    if ($Actual -ne $Expected) {
        throw "Test '$Name' failed.`nExpected:`n$Expected`nActual:`n$Actual"
    }
}

function Assert-Contains {
    param([string]$Name, [string]$Actual, [string]$Pattern)

    if ($Actual -notmatch [regex]::Escape($Pattern)) {
        throw "Test '$Name' failed.`nPattern:`n$Pattern`nActual:`n$Actual"
    }
}

$tmpDir = Join-Path $repoRoot "tests\tmp"
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null

$whileScript = Join-Path $tmpDir "while.syn"
@'
i = 0
sum = 0

while i < 5 {
  i = i + 1
  if i == 3 {
    continue
  }
  sum = sum + i
  if i == 4 {
    break
  }
}

print sum
'@ | Set-Content $whileScript

Assert-Equal "while-loop" (Run-SynOk $whileScript) "7"

$moduloScript = Join-Path $tmpDir "modulo.syn"
@'
print 10 % 3
print "8" + 2
print "8" > "2"
print "8" % 3
'@ | Set-Content $moduloScript

Assert-Equal "modulo-and-coercion" (Run-SynOk $moduloScript) @"
1
82
1
2
"@

$toolScript = Join-Path $tmpDir "agent_tools.syn"
@'
agent ops {
  role: "operator"
  goal: "run local automations"
  tools: [
    { name: "fs", root: "tests/tmp/agent_root" },
    { name: "process", prefix: "cmd /c" },
    { name: "http", base_url: "https://httpbin.org" }
  ]
}

mkdir("tests/tmp/agent_root")
ops.write("note.txt", "hello")
print ops.read("note.txt")
print contains(lower(ops.exec("echo syn")), "syn")
res = ops.http_request("GET", "/status/204", "")
print res.status
'@ | Set-Content $toolScript

Assert-Equal "agent-tool-config" (Run-SynOk $toolScript) @"
hello
1
204
"@

$parserFailScript = Join-Path $tmpDir "parser_fail.syn"
@'
if 1 {
  print "x"
'@ | Set-Content $parserFailScript

$parserFail = Run-SynFail $parserFailScript
Assert-Contains "parser-error" $parserFail "Parser error: expected '}' after block at"
Assert-Contains "parser-error-location" $parserFail "line"
Assert-Contains "parser-error-column" $parserFail "column"

$lexerFailScript = Join-Path $tmpDir "lexer_fail.syn"
@'
print @
'@ | Set-Content $lexerFailScript

$lexerFail = Run-SynFail $lexerFailScript
Assert-Contains "lexer-error" $lexerFail "Lexer error at line 1, column 7"

$runtimeFailScript = Join-Path $tmpDir "runtime_fail.syn"
@'
print {} % 2
'@ | Set-Content $runtimeFailScript

$runtimeFail = Run-SynFail $runtimeFailScript
Assert-Contains "runtime-error" $runtimeFail "Runtime error at line"

Remove-Item (Join-Path $repoRoot "tests\tmp\agent_root") -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $whileScript,$moduloScript,$toolScript,$parserFailScript,$lexerFailScript,$runtimeFailScript -Force -ErrorAction SilentlyContinue

Write-Host "All semantics tests passed."
