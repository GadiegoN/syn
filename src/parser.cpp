#include "parser.hpp"

#include <stdexcept>

namespace {

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokenStream) : tokens(tokenStream) {}

    Program parseProgram() {
        Program program;

        while (!isAtEnd()) {
            program.push_back(parseStatement());
        }

        return program;
    }

private:
    const std::vector<Token>& tokens;
    std::size_t current = 0;

    bool isAtEnd() const {
        return peek().type == EOF_TOKEN;
    }

    const Token& peek() const {
        return tokens[current];
    }

    const Token& previous() const {
        return tokens[current - 1];
    }

    const Token& advance() {
        if (!isAtEnd()) {
            current++;
        }

        return previous();
    }

    bool match(TokenType type) {
        if (peek().type != type) {
            return false;
        }

        advance();
        return true;
    }

    std::unique_ptr<Stmt> parseStatement() {
        if (match(PRINT)) {
            return std::make_unique<PrintStmt>(parseExpression());
        }

        throw std::runtime_error("Parser error: expected a statement.");
    }

    std::unique_ptr<Expr> parseExpression() {
        if (match(STRING)) {
            return std::make_unique<StringExpr>(previous().value);
        }

        if (match(IDENTIFIER)) {
            return std::make_unique<IdentifierExpr>(previous().value);
        }

        throw std::runtime_error("Parser error: expected an expression.");
    }
};

}  // namespace

Program parse(const std::vector<Token>& tokens) {
    Parser parser(tokens);
    return parser.parseProgram();
}
