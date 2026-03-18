#ifndef SYN_INTERPRETER_HPP
#define SYN_INTERPRETER_HPP

#include "ast.hpp"

void interpret(const Program& program);
void interpretIncremental(const Program& program);
void resetInterpreter();

#endif
