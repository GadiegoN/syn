param(
    [string]$Version = "0.1.0-alpha",
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repoRoot "build"
$distDir = Join-Path $repoRoot "dist"
$stagingDir = Join-Path $distDir "syn-$Version-win-x64"
$zipPath = Join-Path $distDir "syn-$Version-win-x64.zip"

cmake -S $repoRoot -B $buildDir | Out-Null
cmake --build $buildDir --config $Config | Out-Null

$binary = Join-Path $buildDir "$Config\syn.exe"
if (-not (Test-Path $binary)) {
    throw "Binary not found: $binary"
}

Remove-Item $stagingDir -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $zipPath -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $stagingDir | Out-Null

Copy-Item $binary (Join-Path $stagingDir "syn.exe")
Copy-Item (Join-Path $repoRoot "README.md") $stagingDir
Copy-Item (Join-Path $repoRoot "LICENSE") $stagingDir
Copy-Item (Join-Path $repoRoot "CHANGELOG.md") $stagingDir
Copy-Item (Join-Path $repoRoot "docs") (Join-Path $stagingDir "docs") -Recurse
Copy-Item (Join-Path $repoRoot "examples") (Join-Path $stagingDir "examples") -Recurse

Compress-Archive -Path (Join-Path $stagingDir "*") -DestinationPath $zipPath

Write-Host "Created release package:"
Write-Host $zipPath
