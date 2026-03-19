# Security Policy

`syn` is currently an alpha-stage local runtime.

## Scope

This project includes:

- a scripting language runtime
- filesystem access
- process execution
- HTTP requests
- local AI and agent features

Because of that, `syn` should be treated as a developer tool with powerful local capabilities, not as a sandboxed environment.

## Current Security Position

- alpha releases are not hardened for untrusted code execution
- agent tools can read files, run commands, and access HTTP endpoints when enabled
- no formal sandboxing guarantees are provided

## Reporting

If you find a security issue, report it privately to the maintainer before opening a public issue.

When reporting:

- describe the impact clearly
- provide reproduction steps
- include environment details
- avoid publishing weaponized proof-of-concept details before a fix is available

## Guidance For Users

- do not run untrusted `.syn` scripts
- do not expose `syn` agent tools to untrusted inputs without an external security boundary
- review agent tool configuration carefully
