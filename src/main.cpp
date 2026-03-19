#include <fstream>
#include <iostream>
#include <sstream>
#include <filesystem>
#include <string>
#include <vector>

#include "interpreter.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "token.hpp"

namespace {

constexpr const char* kVersion = "0.1.0-alpha";

int executeSource(const std::string& source, bool incremental) {
    try {
        std::vector<Token> tokens = tokenize(source);
        Program program = parse(tokens);

        if (incremental) {
            interpretIncremental(std::move(program));
        } else {
            interpret(std::move(program));
        }
    } catch (const std::exception& error) {
        std::cout << error.what() << "\n";
        return 1;
    }

    return 0;
}

int runFile(const std::string& file, const std::vector<std::string>& arguments) {
    std::ifstream input(file);

    if (!input.is_open()) {
        std::cout << "Error: could not open file: " << file << "\n";
        return 1;
    }

    std::stringstream buffer;
    buffer << input.rdbuf();
    setExecutionDirectory(std::filesystem::absolute(file).parent_path().string());
    setCliArguments(arguments);
    return executeSource(buffer.str(), false);
}

int runRepl() {
    resetInterpreter();
    setExecutionDirectory(std::filesystem::current_path().string());
    setCliArguments({});
    std::cout << "syn repl " << kVersion << "\n";
    std::cout << "Type 'exit' to quit.\n";

    std::string line;

    while (true) {
        std::cout << "> ";

        if (!std::getline(std::cin, line)) {
            std::cout << "\n";
            return 0;
        }

        if (line == "exit") {
            return 0;
        }

        if (line.empty()) {
            continue;
        }

        executeSource(line, true);
    }
}

void printUsage() {
    std::cout << "Usage:\n";
    std::cout << "  syn run <file.syn>\n";
    std::cout << "  syn repl\n";
    std::cout << "  syn version\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 1;
    }

    std::string command = argv[1];

    if (command == "run") {
        if (argc < 3) {
            printUsage();
            return 1;
        }

        std::vector<std::string> arguments;

        for (int index = 3; index < argc; index++) {
            arguments.emplace_back(argv[index]);
        }

        return runFile(argv[2], arguments);
    }

    if (command == "repl") {
        return runRepl();
    }

    if (command == "version") {
        std::cout << "syn " << kVersion << "\n";
        return 0;
    }

    printUsage();
    return 1;
}
