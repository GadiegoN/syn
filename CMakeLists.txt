cmake_minimum_required(VERSION 3.16)

project(syn)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

include_directories(includes)

add_executable(syn
    src/main.cpp
    src/lexer.cpp
    src/parser.cpp
    src/interpreter.cpp
    src/interpreter_values.cpp
    src/interpreter_expressions.cpp
    src/interpreter_builtins.cpp
    src/interpreter_agent_methods.cpp
    src/runtime_support.cpp
    src/token.cpp
)

add_test(
    NAME syn_smoke
    COMMAND powershell -ExecutionPolicy Bypass -File ${CMAKE_SOURCE_DIR}/tests/smoke.ps1
)

add_test(
    NAME syn_semantics
    COMMAND powershell -ExecutionPolicy Bypass -File ${CMAKE_SOURCE_DIR}/tests/semantics.ps1
)

add_test(
    NAME syn_parser
    COMMAND powershell -ExecutionPolicy Bypass -File ${CMAKE_SOURCE_DIR}/tests/parser.ps1
)

add_test(
    NAME syn_runtime
    COMMAND powershell -ExecutionPolicy Bypass -File ${CMAKE_SOURCE_DIR}/tests/runtime.ps1
)
