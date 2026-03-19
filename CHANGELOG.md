# Changelog

All notable changes to `syn` will be documented in this file.

The format is based on Keep a Changelog, and this project uses semantic versioning for public releases.

## [0.1.0-alpha] - 2026-03-18

Initial public alpha release.

### Added

- core language pipeline: lexer, parser, AST, interpreter
- CLI commands: `run`, `repl`, `version`
- variables, functions, `return`, `if/else`, `loop`, `while`, `for ... in ...`, `break`, `continue`
- numbers, strings, arrays, objects, indexing, member access, relative `.syn` imports
- arithmetic, comparison, logical operators, comments, assignment by index/member
- standard library for strings, collections, filesystem, HTTP, process execution, environment, time, randomness, and input
- AI integration through local Ollama
- configurable agents with memory, tool configuration, persistence, and tool-backed methods
- smoke, semantics, parser, and runtime test suites
- modularized interpreter runtime internals for values, expressions, builtins, and agent methods

### Notes

- This is an alpha release.
- The language surface is functional, but compatibility is not guaranteed yet.
- Agent/AI workflows are experimental and may change between alpha releases.
