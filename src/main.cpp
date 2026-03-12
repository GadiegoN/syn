#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

#include "lexer.hpp"
#include "token.hpp"

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cout << "Usage: syn run file.syn\n";
        return 1;
    }

    std::string command = argv[1];
    std::string file = argv[2];

    if (command == "run") {
        std::ifstream input(file);

        if (!input.is_open()) {
            std::cout << "Error: could not open file: " << file << "\n";
            return 1;
        }

        std::stringstream buffer;
        buffer << input.rdbuf();
        std::string source = buffer.str();

        std::vector<Token> tokens = tokenize(source);

        for (const Token& token : tokens) {
            std::cout << "TOKEN " << tokenTypeToString(token.type);

            if (token.type == STRING || token.type == IDENTIFIER) {
                std::cout << " \"" << token.value << "\"";
            }

            std::cout << "\n";
        }

        return 0;
    }

    std::cout << "Usage: syn run file.syn\n";
    return 1;
}