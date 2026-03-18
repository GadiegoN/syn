#ifndef SYN_AST_HPP
#define SYN_AST_HPP

#include <memory>
#include <string>
#include <vector>

struct Expr {
    virtual ~Expr() = default;
};

struct StringExpr : Expr {
    explicit StringExpr(std::string literal) : value(std::move(literal)) {}

    std::string value;
};

struct IdentifierExpr : Expr {
    explicit IdentifierExpr(std::string identifier) : name(std::move(identifier)) {}

    std::string name;
};

struct Stmt {
    virtual ~Stmt() = default;
};

struct PrintStmt : Stmt {
    explicit PrintStmt(std::unique_ptr<Expr> expressionNode)
        : expression(std::move(expressionNode)) {}

    std::unique_ptr<Expr> expression;
};

using Program = std::vector<std::unique_ptr<Stmt>>;

#endif
