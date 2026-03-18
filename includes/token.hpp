#ifndef SYN_TOKEN_HPP
#define SYN_TOKEN_HPP

#include <string>

enum TokenType {
    PRINT,
    FN,
    IF,
    LOOP,
    IMPORT,
    AI,
    AGENT,
    ROLE,
    MEMORY,
    TRUE_TOKEN,
    FALSE_TOKEN,
    STRING,
    NUMBER,
    IDENTIFIER,
    EQUAL,
    COLON,
    PLUS,
    DOT,
    LEFT_PAREN,
    RIGHT_PAREN,
    LEFT_BRACE,
    RIGHT_BRACE,
    COMMA,
    EOF_TOKEN
};

struct Token {
    TokenType type;
    std::string value;
};

std::string tokenTypeToString(TokenType type);

#endif
