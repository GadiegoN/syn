#ifndef SYN_LEXER_HPP
#define SYN_LEXER_HPP

#include <string>
#include <vector>
#include "token.hpp"

std::vector<Token> tokenize(const std::string& source);

#endif