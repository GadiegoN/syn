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

        if (std::isalpha(static_cast<unsigned char>(current))) {
            std::string word;

            while (i < source.size() &&
                   std::isalpha(static_cast<unsigned char>(source[i]))) {
                word += source[i];
                i++;
            }

            if (word == "print") {
                tokens.push_back({PRINT, word});
            } else {
                tokens.push_back({IDENTIFIER, word});
            }

            continue;
        }

        if (current == '"') {
            i++;
            std::string value;

            while (i < source.size() && source[i] != '"') {
                value += source[i];
                i++;
            }

            if (i < source.size() && source[i] == '"') {
                i++;
            }

            tokens.push_back({STRING, value});
            continue;
        }

        i++;
    }

    tokens.push_back({EOF_TOKEN, ""});
    return tokens;
}