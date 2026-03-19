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

    std::string formatTokenLocation(const Token& token) const {
        return "line " + std::to_string(token.line) + ", column " + std::to_string(token.column);
    }

    bool isAtEnd() const {
        return peek().kind == EOF_TOKEN;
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

    bool match(SynTokenType type) {
        if (peek().kind != type) {
            return false;
        }

        advance();
        return true;
    }

    const Token& consume(SynTokenType type, const std::string& message) {
        if (peek().kind == type) {
            return advance();
        }

        throw std::runtime_error(
            message + " Got " + tokenTypeToString(peek().kind) + " at " + formatTokenLocation(peek()) + ".");
    }

    std::unique_ptr<Stmt> parseStatement() {
        if (match(FN)) {
            return parseFunctionStatement();
        }

        if (match(AGENT)) {
            return parseAgentStatement();
        }

        if (match(IF)) {
            return parseIfStatement();
        }

        if (match(WHILE)) {
            return parseWhileStatement();
        }

        if (match(FOR)) {
            return parseForStatement();
        }

        if (match(RETURN)) {
            return parseReturnStatement();
        }

        if (match(BREAK)) {
            return std::make_unique<BreakStmt>();
        }

        if (match(CONTINUE)) {
            return std::make_unique<ContinueStmt>();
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

        if (peek().kind == IDENTIFIER) {
            const std::size_t statementStart = current;
            std::unique_ptr<Expr> target = parseAssignmentTarget();

            if (match(EQUAL)) {
                if (const auto* identifier = dynamic_cast<const IdentifierExpr*>(target.get())) {
                    return std::make_unique<AssignmentStmt>(identifier->name, parseExpression());
                }

                if (dynamic_cast<const IndexExpr*>(target.get()) != nullptr) {
                    return std::make_unique<IndexAssignmentStmt>(std::move(target), parseExpression());
                }
            }

            current = statementStart;
        }

        return std::make_unique<ExpressionStmt>(parseExpression());
    }

    std::unique_ptr<Expr> parseExpression() {
        return parseOr();
    }

    std::unique_ptr<Expr> parseOr() {
        std::unique_ptr<Expr> expression = parseAnd();

        while (match(OR)) {
            std::string op = previous().value;
            expression = std::make_unique<BinaryExpr>(
                std::move(expression),
                op,
                parseAnd());
        }

        return expression;
    }

    std::unique_ptr<Expr> parseAnd() {
        std::unique_ptr<Expr> expression = parseComparison();

        while (match(AND)) {
            std::string op = previous().value;
            expression = std::make_unique<BinaryExpr>(
                std::move(expression),
                op,
                parseComparison());
        }

        return expression;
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

    std::unique_ptr<Stmt> parseAgentStatement() {
        std::string name = consume(IDENTIFIER, "Parser error: expected agent name.").value;
        consume(LEFT_BRACE, "Parser error: expected '{' before agent body.");

        std::string role;
        bool memoryEnabled = false;
        std::string model;
        std::string goal;
        std::vector<AgentToolSpec> tools;
        double temperature = 0.7;
        bool roleDefined = false;

        while (!match(RIGHT_BRACE)) {
            if (match(ROLE)) {
                consume(COLON, "Parser error: expected ':' after role.");
                role = consume(STRING, "Parser error: expected string after role:").value;
                roleDefined = true;
                continue;
            }

            if (match(MEMORY)) {
                if (match(TRUE_TOKEN)) {
                    memoryEnabled = true;
                    continue;
                }

                if (match(FALSE_TOKEN)) {
                    memoryEnabled = false;
                    continue;
                }

                throw std::runtime_error("Parser error: expected true or false after memory.");
            }

            if (match(IDENTIFIER)) {
                const std::string field = previous().value;
                consume(COLON, "Parser error: expected ':' after agent field.");

                if (field == "model") {
                    model = consume(STRING, "Parser error: expected string after model:").value;
                    continue;
                }

                if (field == "temperature") {
                    temperature = std::strtod(
                        consume(NUMBER, "Parser error: expected number after temperature:").value.c_str(),
                        nullptr);
                    continue;
                }

                if (field == "goal") {
                    goal = consume(STRING, "Parser error: expected string after goal:").value;
                    continue;
                }

                if (field == "tools") {
                    consume(LEFT_BRACKET, "Parser error: expected '[' after tools:");

                    if (!match(RIGHT_BRACKET)) {
                        do {
                            tools.push_back(parseAgentToolSpec());
                        } while (match(COMMA));

                        consume(RIGHT_BRACKET, "Parser error: expected ']' after tools array.");
                    }

                    continue;
                }

                throw std::runtime_error("Parser error: unsupported agent field '" + field + "'.");
            }

            throw std::runtime_error("Parser error: unsupported field inside agent body.");
        }

        if (!roleDefined) {
            throw std::runtime_error("Parser error: expected role field inside agent body.");
        }

        return std::make_unique<AgentStmt>(
            name,
            role,
            memoryEnabled,
            model,
            temperature,
            goal,
            std::move(tools));
    }

    AgentToolSpec parseAgentToolSpec() {
        if (match(STRING) || match(IDENTIFIER)) {
            return AgentToolSpec{previous().value, "", "", ""};
        }

        if (!match(LEFT_BRACE)) {
            throw std::runtime_error("Parser error: expected tool name or tool object.");
        }

        AgentToolSpec tool;
        bool hasName = false;

        while (!match(RIGHT_BRACE)) {
            const std::string field =
                consume(IDENTIFIER, "Parser error: expected tool field name.").value;
            consume(COLON, "Parser error: expected ':' after tool field.");
            const std::string value =
                consume(STRING, "Parser error: expected string after tool field.").value;

            if (field == "name") {
                tool.name = value;
                hasName = true;
            } else if (field == "root") {
                tool.root = value;
            } else if (field == "prefix") {
                tool.prefix = value;
            } else if (field == "base_url") {
                tool.baseUrl = value;
            } else {
                throw std::runtime_error("Parser error: unsupported tool field '" + field + "'.");
            }

            match(COMMA);
        }

        if (!hasName) {
            throw std::runtime_error("Parser error: tool object requires a name field.");
        }

        return tool;
    }

    std::unique_ptr<Stmt> parseIfStatement() {
        std::unique_ptr<Expr> condition = parseExpression();
        Program thenBranch = parseBlock();
        Program elseBranch;

        if (match(ELSE)) {
            elseBranch = parseBlock();
        }

        return std::make_unique<IfStmt>(std::move(condition), std::move(thenBranch), std::move(elseBranch));
    }

    std::unique_ptr<Stmt> parseReturnStatement() {
        return std::make_unique<ReturnStmt>(parseExpression());
    }

    std::unique_ptr<Stmt> parseWhileStatement() {
        std::unique_ptr<Expr> condition = parseExpression();
        return std::make_unique<WhileStmt>(std::move(condition), parseBlock());
    }

    std::unique_ptr<Stmt> parseForStatement() {
        const std::string iterator =
            consume(IDENTIFIER, "Parser error: expected iterator name after for.").value;
        consume(IN_TOKEN, "Parser error: expected 'in' after for iterator.");
        std::unique_ptr<Expr> iterable = parseExpression();
        return std::make_unique<ForStmt>(iterator, std::move(iterable), parseBlock());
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
                throw std::runtime_error(
                    "Parser error: expected '}' after block at " + formatTokenLocation(peek()) + ".");
            }

            body.push_back(parseStatement());
        }

        return body;
    }

    std::unique_ptr<Expr> parseComparison() {
        std::unique_ptr<Expr> expression = parseAddition();

        while (match(EQUAL_EQUAL) || match(BANG_EQUAL) || match(LESS) || match(LESS_EQUAL) ||
               match(GREATER) || match(GREATER_EQUAL)) {
            std::string op = previous().value;
            expression = std::make_unique<BinaryExpr>(
                std::move(expression),
                op,
                parseAddition());
        }

        return expression;
    }

    std::unique_ptr<Expr> parseAddition() {
        std::unique_ptr<Expr> expression = parseMultiplication();

        while (match(PLUS) || match(MINUS)) {
            std::string op = previous().value;
            expression = std::make_unique<BinaryExpr>(
                std::move(expression),
                op,
                parseMultiplication());
        }

        return expression;
    }

    std::unique_ptr<Expr> parseMultiplication() {
        std::unique_ptr<Expr> expression = parseUnary();

        while (match(STAR) || match(SLASH) || match(PERCENT)) {
            std::string op = previous().value;
            expression = std::make_unique<BinaryExpr>(
                std::move(expression),
                op,
                parseUnary());
        }

        return expression;
    }

    std::unique_ptr<Expr> parseUnary() {
        if (match(MINUS) || match(BANG)) {
            std::string op = previous().value;
            return std::make_unique<UnaryExpr>(op, parseUnary());
        }

        return parsePrimary();
    }

    std::unique_ptr<Expr> parsePrimary() {
        if (match(AI)) {
            return std::make_unique<AIExpr>(parsePrimary());
        }

        if (match(LEFT_BRACKET)) {
            std::vector<std::unique_ptr<Expr>> elements;

            if (!match(RIGHT_BRACKET)) {
                do {
                    elements.push_back(parseExpression());
                } while (match(COMMA));

                consume(RIGHT_BRACKET, "Parser error: expected ']' after array elements.");
            }

            return parsePostfix(std::make_unique<ArrayExpr>(std::move(elements)));
        }

        if (match(LEFT_BRACE)) {
            std::vector<ObjectField> fields;

            if (!match(RIGHT_BRACE)) {
                do {
                    std::string key;

                    if (match(STRING) || match(IDENTIFIER)) {
                        key = previous().value;
                    } else {
                        throw std::runtime_error("Parser error: expected object key.");
                    }

                    consume(COLON, "Parser error: expected ':' after object key.");
                    fields.push_back(ObjectField{key, parseExpression()});
                } while (match(COMMA));

                consume(RIGHT_BRACE, "Parser error: expected '}' after object fields.");
            }

            return parsePostfix(std::make_unique<ObjectExpr>(std::move(fields)));
        }

        if (match(STRING)) {
            return parsePostfix(std::make_unique<StringExpr>(previous().value));
        }

        if (match(NUMBER)) {
            return parsePostfix(
                std::make_unique<NumberExpr>(std::strtod(previous().value.c_str(), nullptr)));
        }

        if (match(TRUE_TOKEN)) {
            return parsePostfix(std::make_unique<NumberExpr>(1.0));
        }

        if (match(FALSE_TOKEN)) {
            return parsePostfix(std::make_unique<NumberExpr>(0.0));
        }

        if (match(IDENTIFIER)) {
            std::string name = previous().value;
            return parsePostfix(std::make_unique<IdentifierExpr>(name));
        }

        if (match(LEFT_PAREN)) {
            std::unique_ptr<Expr> expression = parseExpression();
            consume(RIGHT_PAREN, "Parser error: expected ')' after expression.");
            return parsePostfix(std::move(expression));
        }

        throw std::runtime_error(
            "Parser error at " + formatTokenLocation(peek()) + ": expected an expression.");
    }

    std::unique_ptr<Expr> parseAssignmentTarget() {
        std::string name = consume(IDENTIFIER, "Parser error: expected assignment target.").value;
        std::unique_ptr<Expr> expression = std::make_unique<IdentifierExpr>(name);

        while (true) {
            if (match(DOT)) {
                const std::string member = consumeMemberName();
                expression = std::make_unique<IndexExpr>(
                    std::move(expression),
                    std::make_unique<StringExpr>(member));
                continue;
            }

            if (match(LEFT_BRACKET)) {
                std::unique_ptr<Expr> index = parseExpression();
                consume(RIGHT_BRACKET, "Parser error: expected ']' after index.");
                expression = std::make_unique<IndexExpr>(std::move(expression), std::move(index));
                continue;
            }

            break;
        }

        return expression;
    }

    std::unique_ptr<Expr> parsePostfix(std::unique_ptr<Expr> expression) {
        while (true) {
            if (match(DOT)) {
                const std::string member = consumeMemberName();

                if (match(LEFT_PAREN)) {
                    std::vector<std::unique_ptr<Expr>> arguments = parseArgumentList();
                    expression = std::make_unique<MethodCallExpr>(
                        std::move(expression), member, std::move(arguments));
                    continue;
                }

                expression = std::make_unique<MemberExpr>(std::move(expression), member);
                continue;
            }

            if (match(LEFT_PAREN)) {
                const auto* identifier = dynamic_cast<const IdentifierExpr*>(expression.get());

                if (identifier == nullptr) {
                    throw std::runtime_error("Parser error: can only call named functions.");
                }

                std::vector<std::unique_ptr<Expr>> arguments = parseArgumentList();
                expression = std::make_unique<CallExpr>(identifier->name, std::move(arguments));
                continue;
            }

            if (match(LEFT_BRACKET)) {
                std::unique_ptr<Expr> index = parseExpression();
                consume(RIGHT_BRACKET, "Parser error: expected ']' after index.");
                expression = std::make_unique<IndexExpr>(std::move(expression), std::move(index));
                continue;
            }

            return expression;
        }
    }

    std::vector<std::unique_ptr<Expr>> parseArgumentList() {
        std::vector<std::unique_ptr<Expr>> arguments;

        if (!match(RIGHT_PAREN)) {
            do {
                arguments.push_back(parseExpression());
            } while (match(COMMA));

            consume(RIGHT_PAREN, "Parser error: expected ')' after arguments.");
        }

        return arguments;
    }

    std::string consumeMemberName() {
        if (match(IDENTIFIER) || match(ROLE) || match(MEMORY)) {
            return previous().value;
        }

            throw std::runtime_error(
                "Parser error at " + formatTokenLocation(peek()) + ": expected member name after '.'.");
    }
};

}  // namespace

Program parse(const std::vector<Token>& tokens) {
    Parser parser(tokens);
    return parser.parseProgram();
}
