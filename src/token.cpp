#include "token.hpp"

std::string tokenTypeToString(TokenType type) {
    switch (type) {
        case PRINT:
            return "PRINT";
        case FN:
            return "FN";
        case IF:
            return "IF";
        case LOOP:
            return "LOOP";
        case IMPORT:
            return "IMPORT";
        case AI:
            return "AI";
        case AGENT:
            return "AGENT";
        case ROLE:
            return "ROLE";
        case MEMORY:
            return "MEMORY";
        case TRUE_TOKEN:
            return "TRUE";
        case FALSE_TOKEN:
            return "FALSE";
        case STRING:
            return "STRING";
        case NUMBER:
            return "NUMBER";
        case IDENTIFIER:
            return "IDENTIFIER";
        case EQUAL:
            return "EQUAL";
        case COLON:
            return "COLON";
        case PLUS:
            return "PLUS";
        case DOT:
            return "DOT";
        case LEFT_PAREN:
            return "LEFT_PAREN";
        case RIGHT_PAREN:
            return "RIGHT_PAREN";
        case LEFT_BRACE:
            return "LEFT_BRACE";
        case RIGHT_BRACE:
            return "RIGHT_BRACE";
        case COMMA:
            return "COMMA";
        case EOF_TOKEN:
            return "EOF";
        default:
            return "UNKNOWN";
    }
}
