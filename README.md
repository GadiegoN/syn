# syn

`syn` is an experimental interpreted language built in C++ with a strong focus on local AI, agents, and automation.

The project started as a small language pipeline and has grown into a usable scripting runtime with:

- lexer, parser, AST, and interpreter
- CLI with `run`, `repl`, and `version`
- functions, control flow, collections, objects, modules, and comments
- local AI calls through Ollama
- configurable agents with memory and tool access
- standard library for strings, filesystem, HTTP, environment, process execution, time, randomness, and input

## Pipeline

```text
source file
  -> lexer
  -> parser
  -> AST
  -> interpreter
  -> output
```

## Current Commands

```text
syn run <file.syn> [args...]
syn repl
syn version
```

## Language Features

Core language:

- `print`
- variables
- functions with `return`
- `if / else`
- `loop`
- `for ... in ...`
- `break` / `continue`
- arithmetic, comparison, and logical operators
- line comments with `//`

Data types:

- strings
- numbers
- arrays
- objects

Modules:

- `import module_name`
- relative `.syn` module loading

AI and agents:

- `import ai`
- `ai "prompt"`
- `agent { ... }`
- agent memory
- agent tools
- Ollama integration

## Syntax Examples

Hello:

```syn
print "hello from syn"
```

Functions:

```syn
fn greet(name) {
  return "Hello " + name
}

print greet("Dev")
```

Collections:

```syn
person = {
  name: "Ana",
  city: "Recife"
}

print person.name
person.city = "Sao Paulo"
print person
```

Loops:

```syn
nums = [1, 2, 3, 4]
sum = 0

for n in nums {
  if n == 3 {
    continue
  }

  sum = sum + n
}

print sum
```

Modules:

```syn
import module_math

print square(5)
print cube(3)
```

Direct AI:

```syn
import ai
print ai "Explain entropy in one sentence."
```

Agents:

```syn
import ai

agent professor {
  role: "physics teacher"
  goal: "explain clearly"
  memory true
  model: "llama3.2:1b"
  temperature: 0.2
  tools: ["http", "fs", "process"]
}

print professor.ask("Explain entropy in one short sentence.")
```

## Agent Capabilities

Supported agent fields:

- `role: "..."` required
- `goal: "..."` optional
- `memory true|false`
- `model: "..."` optional
- `temperature: <number>`
- `tools: ["fs", "http", "process"]`

Supported agent methods:

- `agent.ask(prompt)`
- `agent.remember(text)`
- `agent.history()`
- `agent.clear()`
- `agent.save(path)`
- `agent.load(path)`
- `agent.tools()`
- `agent.http_get(url)`
- `agent.http_request(method, url, body, headers?)`
- `agent.exec(command)`
- `agent.run(command)`
- `agent.read(path)`
- `agent.write(path, content)`
- `agent.append(path, content)`
- `agent.list(path)`

## Standard Library

Strings:

- `str(x)`
- `num(x)`
- `contains(text, part)`
- `starts_with(text, prefix)`
- `ends_with(text, suffix)`
- `split(text, separator)`
- `join(array, separator)`
- `replace(text, search, replacement)`
- `trim(text)`
- `lower(text)`
- `upper(text)`

Collections:

- `len(value)`
- `push(array, value)`
- `pop(array)`
- `keys(object)`
- `values(object)`

Filesystem:

- `read_file(path)`
- `write_file(path, content)`
- `append_file(path, content)`
- `exists(path)`
- `delete_file(path)`
- `list_dir(path)`
- `mkdir(path)`
- `is_file(path)`
- `is_dir(path)`
- `copy_file(from, to)`
- `move_file(from, to)`
- `path_join(a, b)`
- `filename(path)`
- `parent_dir(path)`

Runtime / environment:

- `env(name)`
- `cwd()`
- `args()`
- `time()`
- `sleep(ms)`
- `rand()`
- `rand_int(min, max)`
- `input(prompt)`

HTTP / process:

- `http_get(url)`
- `http_post(url, body)`
- `http_request(method, url, body, headers?)`
- `exec(command)`
- `run(command)`

## Examples

Examples in [examples](d:\www2\lp\syn\examples):

- `hello.syn`
- `functions.syn`
- `collections.syn`
- `module_math.syn`
- `modules.syn`
- `filesystem.syn`
- `http.syn`
- `agents.syn`
- `runtime.syn`

Run one example:

```cmd
.\build\Debug\syn.exe run examples\hello.syn
```

Run an example with script args:

```cmd
.\build\Debug\syn.exe run examples\runtime.syn alpha beta
```

## Build

Configure:

```powershell
cmake -S . -B build
```

Build:

```powershell
cmake --build build
```

Binary:

```text
build/Debug/syn.exe
```

## Quick Start On Windows

If you want to restore a fresh terminal session quickly:

```cmd
D:
cd \www2\lp\syn
chcp 65001
set SYN_OLLAMA_MODEL=llama3.2:1b
.\build\Debug\syn.exe run examples\hello.syn
```

Open the REPL:

```cmd
.\build\Debug\syn.exe repl
```

Show version:

```cmd
.\build\Debug\syn.exe version
```

## Ollama

`ai "prompt"` and `agent.ask(...)` require a local Ollama server.

The runtime uses:

- `http://localhost:11434`
- model from `SYN_OLLAMA_MODEL`
- fallback model `llama3.2`

Recommended setup:

```cmd
set SYN_OLLAMA_MODEL=llama3.2:1b
```

If your terminal shows broken accents:

```cmd
chcp 65001
```

## Testing

This repository now includes a small automated smoke test suite.

Run it after building:

```powershell
powershell -ExecutionPolicy Bypass -File tests\smoke.ps1
```

Or through CTest:

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

## Status

The original roadmap is already complete in a functional form.

The next major improvements are no longer about making the language exist, but about making it more coherent and maintainable:

- stronger agent workflows
- better docs and examples
- broader automated test coverage
- interpreter refactoring as the standard library grows
