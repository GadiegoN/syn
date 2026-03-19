# Contributing

`syn` is currently in an alpha phase. Contributions are welcome, but the project is still shaping the language surface and runtime architecture.

## Development Setup

1. Configure the build:

```powershell
cmake -S . -B build
```

2. Build:

```powershell
cmake --build build
```

3. Run tests:

```powershell
powershell -ExecutionPolicy Bypass -File tests\smoke.ps1
powershell -ExecutionPolicy Bypass -File tests\semantics.ps1
powershell -ExecutionPolicy Bypass -File tests\parser.ps1
powershell -ExecutionPolicy Bypass -File tests\runtime.ps1
ctest --test-dir build -C Debug --output-on-failure
```

## Contribution Guidelines

- Keep changes scoped and intentional.
- Add or update tests for behavioral changes.
- Prefer preserving language consistency over adding one-off features.
- Avoid breaking documented syntax without updating docs and examples in the same change.
- If a change affects public behavior, update `README.md` and `CHANGELOG.md`.

## Areas That Need Care

- parser and runtime error quality
- type/coercion semantics
- agent tools and security boundaries
- module/import behavior
- release packaging and Windows UX

## Pull Requests

Good pull requests usually include:

- a short problem statement
- the design choice made
- tests covering the change
- documentation updates when public behavior changes
