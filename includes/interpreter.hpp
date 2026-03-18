#ifndef SYN_INTERPRETER_HPP
#define SYN_INTERPRETER_HPP

#include "ast.hpp"

void interpret(Program program);
void interpretIncremental(Program program);
void resetInterpreter();
void setExecutionDirectory(const std::string& directory);
void setCliArguments(const std::vector<std::string>& arguments);

#endif
