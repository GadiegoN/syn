#ifndef SYN_TOKEN_HPP
#define SYN_TOKEN_HPP

#include <string>

enum SynTokenType {
    PRINT,
    FN,
    IF,
    ELSE,
    WHILE,
    FOR,
    IN_TOKEN,
    RETURN,
    BREAK,
    CONTINUE,
    LOOP,
    IMPORT,
    AI,
    AGENT,
    ROLE,
    MEMORY,
    AND,
    OR,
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
    PERCENT,
    DOT,
    LEFT_PAREN,
    RIGHT_PAREN,
    LEFT_BRACE,
    RIGHT_BRACE,
    LEFT_BRACKET,
    RIGHT_BRACKET,
    COMMA,
    EOF_TOKEN
};

struct Token {
    SynTokenType kind;
    std::string value;
    int line;
    int column;
};

std::string tokenTypeToString(SynTokenType type);

#endif
