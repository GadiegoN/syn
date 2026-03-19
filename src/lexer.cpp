#include "lexer.hpp"

#include <cctype>
#include <stdexcept>

namespace {

std::string formatLocation(int line, int column) {
    return "line " + std::to_string(line) + ", column " + std::to_string(column);
}

}  // namespace

std::vector<Token> tokenize(const std::string& source) {
    std::vector<Token> tokens;
    std::size_t i = 0;
    int line = 1;
    int column = 1;

    const auto pushToken = [&](SynTokenType kind, const std::string& value, int tokenLine, int tokenColumn) {
        tokens.push_back({kind, value, tokenLine, tokenColumn});
    };

    const auto advance = [&](std::size_t count = 1) {
        for (std::size_t step = 0; step < count; step++) {
            if (i >= source.size()) {
                return;
            }

            if (source[i] == '\n') {
                line++;
                column = 1;
            } else {
                column++;
            }

            i++;
        }
    };

    while (i < source.size()) {
        char current = source[i];

        if (std::isspace(static_cast<unsigned char>(current))) {
            advance();
            continue;
        }

        const int tokenLine = line;
        const int tokenColumn = column;

        if (std::isalpha(static_cast<unsigned char>(current)) || current == '_') {
            std::string word;

            while (i < source.size() &&
                   (std::isalnum(static_cast<unsigned char>(source[i])) || source[i] == '_')) {
                word += source[i];
                advance();
            }

            if (word == "print") {
                pushToken(PRINT, word, tokenLine, tokenColumn);
            } else if (word == "fn") {
                pushToken(FN, word, tokenLine, tokenColumn);
            } else if (word == "if") {
                pushToken(IF, word, tokenLine, tokenColumn);
            } else if (word == "else") {
                pushToken(ELSE, word, tokenLine, tokenColumn);
            } else if (word == "while") {
                pushToken(WHILE, word, tokenLine, tokenColumn);
            } else if (word == "for") {
                pushToken(FOR, word, tokenLine, tokenColumn);
            } else if (word == "in") {
                pushToken(IN_TOKEN, word, tokenLine, tokenColumn);
            } else if (word == "return") {
                pushToken(RETURN, word, tokenLine, tokenColumn);
            } else if (word == "break") {
                pushToken(BREAK, word, tokenLine, tokenColumn);
            } else if (word == "continue") {
                pushToken(CONTINUE, word, tokenLine, tokenColumn);
            } else if (word == "loop") {
                pushToken(LOOP, word, tokenLine, tokenColumn);
            } else if (word == "import") {
                pushToken(IMPORT, word, tokenLine, tokenColumn);
            } else if (word == "ai") {
                pushToken(AI, word, tokenLine, tokenColumn);
            } else if (word == "agent") {
                pushToken(AGENT, word, tokenLine, tokenColumn);
            } else if (word == "role") {
                pushToken(ROLE, word, tokenLine, tokenColumn);
            } else if (word == "memory") {
                pushToken(MEMORY, word, tokenLine, tokenColumn);
            } else if (word == "and") {
                pushToken(AND, word, tokenLine, tokenColumn);
            } else if (word == "or") {
                pushToken(OR, word, tokenLine, tokenColumn);
            } else if (word == "true") {
                pushToken(TRUE_TOKEN, word, tokenLine, tokenColumn);
            } else if (word == "false") {
                pushToken(FALSE_TOKEN, word, tokenLine, tokenColumn);
            } else {
                pushToken(IDENTIFIER, word, tokenLine, tokenColumn);
            }

            continue;
        }

        if (current == '"') {
            advance();
            std::string value;
            bool terminated = false;

            while (i < source.size()) {
                if (source[i] == '"') {
                    advance();
                    terminated = true;
                    break;
                }

                if (source[i] == '\\' && i + 1 < source.size()) {
                    advance();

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

                    advance();
                    continue;
                }

                value += source[i];
                advance();
            }

            if (!terminated) {
                throw std::runtime_error(
                    "Lexer error at " + formatLocation(tokenLine, tokenColumn) +
                    ": unterminated string.");
            }

            pushToken(STRING, value, tokenLine, tokenColumn);
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(current))) {
            std::string number;

            while (i < source.size() &&
                   std::isdigit(static_cast<unsigned char>(source[i]))) {
                number += source[i];
                advance();
            }

            if (i < source.size() && source[i] == '.') {
                number += source[i];
                advance();

                while (i < source.size() &&
                       std::isdigit(static_cast<unsigned char>(source[i]))) {
                    number += source[i];
                    advance();
                }
            }

            pushToken(NUMBER, number, tokenLine, tokenColumn);
            continue;
        }

        if (current == '=') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                pushToken(EQUAL_EQUAL, "==", tokenLine, tokenColumn);
                advance(2);
                continue;
            }

            pushToken(EQUAL, "=", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '!') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                pushToken(BANG_EQUAL, "!=", tokenLine, tokenColumn);
                advance(2);
                continue;
            }

            pushToken(BANG, "!", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '<') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                pushToken(LESS_EQUAL, "<=", tokenLine, tokenColumn);
                advance(2);
                continue;
            }

            pushToken(LESS, "<", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '>') {
            if (i + 1 < source.size() && source[i + 1] == '=') {
                pushToken(GREATER_EQUAL, ">=", tokenLine, tokenColumn);
                advance(2);
                continue;
            }

            pushToken(GREATER, ">", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == ':') {
            pushToken(COLON, ":", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '+') {
            pushToken(PLUS, "+", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '-') {
            pushToken(MINUS, "-", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '*') {
            pushToken(STAR, "*", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '/') {
            if (i + 1 < source.size() && source[i + 1] == '/') {
                advance(2);

                while (i < source.size() && source[i] != '\n') {
                    advance();
                }

                continue;
            }

            pushToken(SLASH, "/", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '%') {
            pushToken(PERCENT, "%", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '.') {
            pushToken(DOT, ".", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '(') {
            pushToken(LEFT_PAREN, "(", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == ')') {
            pushToken(RIGHT_PAREN, ")", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '{') {
            pushToken(LEFT_BRACE, "{", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '}') {
            pushToken(RIGHT_BRACE, "}", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == '[') {
            pushToken(LEFT_BRACKET, "[", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == ']') {
            pushToken(RIGHT_BRACKET, "]", tokenLine, tokenColumn);
            advance();
            continue;
        }

        if (current == ',') {
            pushToken(COMMA, ",", tokenLine, tokenColumn);
            advance();
            continue;
        }

        throw std::runtime_error(
            "Lexer error at " + formatLocation(tokenLine, tokenColumn) +
            ": unexpected character '" + std::string(1, current) + "'.");
    }

    pushToken(EOF_TOKEN, "", line, column);
    return tokens;
}
