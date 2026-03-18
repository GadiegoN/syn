#ifndef SYN_TOKEN_HPP
#define SYN_TOKEN_HPP

#include <string>

enum TokenType {
    PRINT,
    FN,
    IF,
    ELSE,
    RETURN,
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
    EQUAL_EQUAL,
    BANG,
    BANG_EQUAL,
    LESS,
    LESS_EQUAL,
    GREATER,
    GREATER_EQUAL,
    COLON,
    PLUS,
    MINUS,
    STAR,
    SLASH,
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
