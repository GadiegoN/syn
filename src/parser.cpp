#include "parser.hpp"

#include <cstdlib>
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

    const Token& peekNext() const {
        if (current + 1 >= tokens.size()) {
            return tokens.back();
        }

        return tokens[current + 1];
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

    const Token& consume(TokenType type, const std::string& message) {
        if (peek().type == type) {
            return advance();
        }

        throw std::runtime_error(message);
    }

    std::unique_ptr<Stmt> parseStatement() {
        if (match(FN)) {
            return parseFunctionStatement();
        }

        if (match(IF)) {
            return parseIfStatement();
        }

        if (match(LOOP)) {
            return parseLoopStatement();
        }

        if (match(IMPORT)) {
            return parseImportStatement();
        }

        if (match(PRINT)) {
            return std::make_unique<PrintStmt>(parseExpression());
        }

        if (peek().type == IDENTIFIER && peekNext().type == EQUAL) {
            std::string name = advance().value;
            advance();
            return std::make_unique<AssignmentStmt>(name, parseExpression());
        }

        return std::make_unique<ExpressionStmt>(parseExpression());
    }

    std::unique_ptr<Expr> parseExpression() {
        return parseAddition();
    }

    std::unique_ptr<Stmt> parseFunctionStatement() {
        std::string name = consume(IDENTIFIER, "Parser error: expected function name.").value;
        consume(LEFT_PAREN, "Parser error: expected '(' after function name.");

        std::vector<std::string> parameters;

        if (!match(RIGHT_PAREN)) {
            do {
                parameters.push_back(
                    consume(IDENTIFIER, "Parser error: expected parameter name.").value);
            } while (match(COMMA));

            consume(RIGHT_PAREN, "Parser error: expected ')' after parameters.");
        }

        return std::make_unique<FunctionStmt>(name, std::move(parameters), parseBlock());
    }

    std::unique_ptr<Stmt> parseIfStatement() {
        std::unique_ptr<Expr> condition = parseExpression();
        return std::make_unique<IfStmt>(std::move(condition), parseBlock());
    }

    std::unique_ptr<Stmt> parseLoopStatement() {
        std::unique_ptr<Expr> count = parseExpression();
        return std::make_unique<LoopStmt>(std::move(count), parseBlock());
    }

    std::unique_ptr<Stmt> parseImportStatement() {
        std::string module;

        if (match(IDENTIFIER) || match(AI)) {
            module = previous().value;
        } else {
            throw std::runtime_error("Parser error: expected module name after import.");
        }

        return std::make_unique<ImportStmt>(module);
    }

    Program parseBlock() {
        consume(LEFT_BRACE, "Parser error: expected '{' before block.");

        Program body;

        while (!match(RIGHT_BRACE)) {
            if (isAtEnd()) {
                throw std::runtime_error("Parser error: expected '}' after block.");
            }

            body.push_back(parseStatement());
        }

        return body;
    }

    std::unique_ptr<Expr> parseAddition() {
        std::unique_ptr<Expr> expression = parsePrimary();

        while (match(PLUS)) {
            std::string op = previous().value;
            expression = std::make_unique<BinaryExpr>(
                std::move(expression),
                op,
                parsePrimary());
        }

        return expression;
    }

    std::unique_ptr<Expr> parsePrimary() {
        if (match(AI)) {
            return std::make_unique<AIExpr>(parsePrimary());
        }

        if (match(STRING)) {
            return std::make_unique<StringExpr>(previous().value);
        }

        if (match(NUMBER)) {
            return std::make_unique<NumberExpr>(std::strtod(previous().value.c_str(), nullptr));
        }

        if (match(IDENTIFIER)) {
            std::string name = previous().value;

            if (match(LEFT_PAREN)) {
                std::vector<std::unique_ptr<Expr>> arguments;

                if (!match(RIGHT_PAREN)) {
                    do {
                        arguments.push_back(parseExpression());
                    } while (match(COMMA));

                    consume(RIGHT_PAREN, "Parser error: expected ')' after arguments.");
                }

                return std::make_unique<CallExpr>(name, std::move(arguments));
            }

            return std::make_unique<IdentifierExpr>(name);
        }

        if (match(LEFT_PAREN)) {
            std::unique_ptr<Expr> expression = parseExpression();
            consume(RIGHT_PAREN, "Parser error: expected ')' after expression.");
            return expression;
        }

        throw std::runtime_error("Parser error: expected an expression.");
    }
};

}  // namespace

Program parse(const std::vector<Token>& tokens) {
    Parser parser(tokens);
    return parser.parseProgram();
}
