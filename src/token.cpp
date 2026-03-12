#include "token.hpp"

std::string tokenTypeToString(TokenType type) {
    switch (type) {
        case PRINT:
            return "PRINT";
        case STRING:
            return "STRING";
        case IDENTIFIER:
            return "IDENTIFIER";
        case EOF_TOKEN:
            return "EOF";
        default:
            return "UNKNOWN";
    }
}