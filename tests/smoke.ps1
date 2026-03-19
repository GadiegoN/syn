$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$binary = Join-Path $repoRoot "build\Debug\syn.exe"

if (-not (Test-Path $binary)) {
    throw "Binary not found: $binary"
}

function Run-Syn {
    param(
        [string]$ScriptPath,
        [string[]]$ScriptArgs = @()
    )

    $output = & $binary run $ScriptPath @ScriptArgs 2>&1
    if ($LASTEXITCODE -ne 0) {
        throw "syn failed for '$ScriptPath':`n$output"
    }

    return (($output | Out-String).TrimEnd() -replace "`r", "")
}

function Assert-Equal {
    param(
        [string]$Name,
        [string]$Actual,
        [string]$Expected
    )

    if ($Actual -ne $Expected) {
        throw "Test '$Name' failed.`nExpected:`n$Expected`nActual:`n$Actual"
    }
}

Assert-Equal "hello" (Run-Syn (Join-Path $repoRoot "examples\hello.syn")) @"
hello from syn
10
"@

Assert-Equal "functions" (Run-Syn (Join-Path $repoRoot "examples\functions.syn")) @"
Hello Dev
42
"@

Assert-Equal "collections" (Run-Syn (Join-Path $repoRoot "examples\collections.syn")) @"
Ana
{"city": Sao Paulo, "name": Ana}
[a, b, c]
a-b-c
ba123123
"@

Assert-Equal "modules" (Run-Syn (Join-Path $repoRoot "examples\modules.syn")) @"
25
27
"@

$runtimeOutput = Run-Syn (Join-Path $repoRoot "examples\runtime.syn") @("alpha", "beta")
if ($runtimeOutput -notmatch "\[alpha, beta\]") {
    throw "Test 'runtime args' failed.`nOutput:`n$runtimeOutput"
}
if ($runtimeOutput -notmatch "HI") {
    throw "Test 'runtime strings' failed.`nOutput:`n$runtimeOutput"
}

$tempDir = Join-Path $repoRoot "tests\tmp"
New-Item -ItemType Directory -Force -Path $tempDir | Out-Null
$fsScript = Join-Path $tempDir "fs_check.syn"
@'
base = path_join("tests", "tmp_fs")
mkdir(base)

file = path_join(base, "note.txt")
write_file(file, "line 1")
append_file(file, "\nline 2")

print is_dir(base)
print is_file(file)
print filename(file)
print contains(read_file(file), "line 2")
print contains(join(list_dir(base), ","), "note.txt")
delete_file(file)
'@ | Set-Content $fsScript

Assert-Equal "filesystem" (Run-Syn $fsScript) @"
1
1
note.txt
1
1
"@

Remove-Item (Join-Path $repoRoot "tests\tmp_fs") -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $fsScript -Force -ErrorAction SilentlyContinue

Write-Host "All smoke tests passed."
