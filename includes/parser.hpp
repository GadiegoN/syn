#ifndef SYN_PARSER_HPP
#define SYN_PARSER_HPP

#include <vector>

#include "ast.hpp"
#include "token.hpp"

Program parse(const std::vector<Token>& tokens);

#endif
