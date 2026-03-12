#ifndef SYN_TOKEN_HPP
#define SYN_TOKEN_HPP

#include <string>

enum TokenType {
    PRINT,
    STRING,
    IDENTIFIER,
    EOF_TOKEN
};

struct Token {
    TokenType type;
    std::string value;
};

std::string tokenTypeToString(TokenType type);

#endif