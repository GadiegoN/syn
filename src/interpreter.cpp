#include "interpreter.hpp"

#include <iostream>
#include <stdexcept>

namespace {

std::string evaluate(const Expr& expression) {
    if (const auto* stringExpr = dynamic_cast<const StringExpr*>(&expression)) {
        return stringExpr->value;
    }

    if (const auto* identifierExpr = dynamic_cast<const IdentifierExpr*>(&expression)) {
        throw std::runtime_error("Runtime error: undefined variable '" + identifierExpr->name + "'.");
    }

    throw std::runtime_error("Runtime error: unsupported expression.");
}

void execute(const Stmt& statement) {
    if (const auto* printStmt = dynamic_cast<const PrintStmt*>(&statement)) {
        std::cout << evaluate(*printStmt->expression) << "\n";
        return;
    }

    throw std::runtime_error("Runtime error: unsupported statement.");
}

}  // namespace

void interpret(const Program& program) {
    for (const auto& statement : program) {
        execute(*statement);
    }
}
