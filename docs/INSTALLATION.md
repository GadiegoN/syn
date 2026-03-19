# Installation

## Status

`syn` is currently distributed as an alpha command-line runtime for Windows.

At this stage, the simplest installation path is downloading a release zip from GitHub Releases and running `syn.exe` directly.

## Option 1: Use a Release Binary

1. Download the latest Windows release zip.
2. Extract it anywhere, for example:

```text
D:\Apps\syn
```

3. Run:

```cmd
syn.exe version
```

Expected output:

```text
syn 0.1.0-alpha
```

## Option 2: Build From Source

Requirements:

- CMake 3.16+
- a C++17 compiler
- Windows build tools compatible with CMake

Build:

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

Binary:

```text
build\Debug\syn.exe
```

## Local AI Support

`ai "prompt"` and agent `.ask()` require a local Ollama server.

Recommended environment variable:

```cmd
set SYN_OLLAMA_MODEL=llama3.2:1b
```

## First Run

```cmd
syn.exe run examples\hello.syn
syn.exe repl
syn.exe version
```
