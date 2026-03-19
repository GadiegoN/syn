#include "lexer.hpp"

#include <cctype>

std::vector<Token> tokenize(const std::string& source) {
    std::vector<Token> tokens;
    std::size_t i = 0;

    while (i < source.size()) {
        char current = source[i];

        if (std::isspace(static_cast<unsigned char>(current))) {
            i++;
            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(current)) || current == '_') {
            std::string word;

            while (i < source.size() &&
                   (std::isalnum(static_cast<unsigned char>(source[i])) || source[i] == '_')) {
                word += source[i];
                i++;
            }

            if (word == "print") {
                tokens.push_back({PRINT, word});
            } else if (word == "fn") {
                tokens.push_back({FN, word});
            } else if (word == "if") {
                tokens.push_back({IF, word});
            } else if (word == "else") {
                tokens.push_back({ELSE, word});
            } else if (word == "while") {
                tokens.push_back({WHILE, word});
            } else if (word == "for") {
                tokens.push_back({FOR, word});
            } else if (word == "in") {
                tokens.push_back({IN_TOKEN, word});
            } else if (word == "return") {
                tokens.push_back({RETURN, word});
            } else if (word == "break") {
                tokens.push_back({BREAK, word});
            } else if (word == "continue") {
                tokens.push_back({CONTINUE, word});
            } else if (word == "loop") {
                tokens.push_back({LOOP, word});
            } else if (word == "import") {
                tokens.push_back({IMPORT, word});
            } else if (word == "ai") {
                tokens.push_back({AI, word});
            } else if (word == "agent") {
                tokens.push_back({AGENT, word});
            } else if (word == "role") {
                tokens.push_back({ROLE, word});
            } else if (word == "memory") {
                tokens.push_back({MEMORY, word});
            } else if (word == "and") {
                tokens.push_back({AND, word});
            } else if (word == "or") {
                tokens.push_back({OR, word});
            } else if (word == "true") {
                tokens.push_back({TRUE_TOKEN, word});
            } else if (word == "false") {
                tokens.push_back({FALSE_TOKEN, word});
            } else {
                tokens.push_back({IDENTIFIER, word});
            }

            continue;
        }

        if (current == '"') {
            i++;
            std::string value;

            while (i < source.size() && source[i] != '"') {
                if (source[i] == '\\' && i + 1 < source.size()) {
                    i++;

                    switch (source[i]) {
                        case 'n':
                            value += '\n';
                            break;
                        case 'r':
                            value += '\r';
                            break;
                        case 't':
                            value += '\t';
                            break;
                        case '"':
                            value += '"';
                            break;
                        case '\\':
                            value += '\\';
                            break;
                        default:
                            value += source[i];
                            break;
                    }

                    i++;
                    continue;
                }

                value += source[i];
                i++;
            }

            if (i < source.size() && source[i] == '"') {
                i++;
            }

            tokens.push_back({STRING, value});
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(current))) {
            std::string number;

            while (i < source.size() &&
                   std::isdigit(static_cast<unsigned char>(source[i]))) {
                number += source[i];
                i++;
            }

            if (i < source.size() && source[i] == '.') {
                number += source[i];
                i++;

                while (i < source.size() &&
                       std::isdigit(static_cast<unsigned char>(source[i]))) {
                    number += source[i];
                    i++;
                }
            }

            tokens.push_back({NUMBER, number});
            continue;
        }

        if (current == '=') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                tokens.push_back({EQUAL_EQUAL, "=="});
                i += 2;
                continue;
            }

            tokens.push_back({EQUAL, "="});
            i++;
            continue;
        }

        if (current == '!') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                tokens.push_back({BANG_EQUAL, "!="});
                i += 2;
                continue;
            }

            tokens.push_back({BANG, "!"});
            i++;
            continue;
        }

        if (current == '<') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                tokens.push_back({LESS_EQUAL, "<="});
                i += 2;
                continue;
            }

            tokens.push_back({LESS, "<"});
            i++;
            continue;
        }

        if (current == '>') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                tokens.push_back({GREATER_EQUAL, ">="});
                i += 2;
                continue;
            }

            tokens.push_back({GREATER, ">"});
            i++;
            continue;
        }

        if (current == ':') {
            tokens.push_back({COLON, ":"});
            i++;
            continue;
        }

        if (current == '+') {
            tokens.push_back({PLUS, "+"});
            i++;
            continue;
        }

        if (current == '-') {
            tokens.push_back({MINUS, "-"});
            i++;
            continue;
        }

        if (current == '*') {
            tokens.push_back({STAR, "*"});
            i++;
            continue;
        }

        if (current == '/') {
            if (i + 1 < source.size() && source[i + 1] == '/') {
                i += 2;

                while (i < source.size() && source[i] != '\n') {
                    i++;
                }

                continue;
            }

            tokens.push_back({SLASH, "/"});
            i++;
            continue;
        }

        if (current == '%') {
            tokens.push_back({PERCENT, "%"});
            i++;
            continue;
        }

        if (current == '.') {
            tokens.push_back({DOT, "."});
            i++;
            continue;
        }

        if (current == '(') {
            tokens.push_back({LEFT_PAREN, "("});
            i++;
            continue;
        }

        if (current == ')') {
            tokens.push_back({RIGHT_PAREN, ")"});
            i++;
            continue;
        }

        if (current == '{') {
            tokens.push_back({LEFT_BRACE, "{"});
            i++;
            continue;
        }

        if (current == '}') {
            tokens.push_back({RIGHT_BRACE, "}"});
            i++;
            continue;
        }

        if (current == '[') {
            tokens.push_back({LEFT_BRACKET, "["});
            i++;
            continue;
        }

        if (current == ']') {
            tokens.push_back({RIGHT_BRACKET, "]"});
            i++;
            continue;
        }

        if (current == ',') {
            tokens.push_back({COMMA, ","});
            i++;
            continue;
        }

        i++;
    }

    tokens.push_back({EOF_TOKEN, ""});
    return tokens;
}
