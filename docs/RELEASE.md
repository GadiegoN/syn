# Release Guide

This repository is currently prepared for manual alpha releases on GitHub.

## Release Process

1. Ensure the version string is correct in:

```text
src/main.cpp
```

2. Update:

- `README.md`
- `CHANGELOG.md`

3. Run validation:

```powershell
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

4. Build the release package:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -Version 0.1.0-alpha -Config Release
```

5. Create a GitHub release tag, for example:

```text
v0.1.0-alpha
```

6. Upload the generated zip from:

```text
dist\
```

## Release Notes Template

Suggested structure:

- summary of the release
- language/runtime highlights
- tooling/tests/documentation changes
- alpha stability warning
- Ollama requirement for AI features

## Alpha Policy

- Alpha releases may break compatibility.
- Experimental features may change without migration support.
- Public release notes should explicitly call out unstable areas.
