#ifndef SYN_AST_HPP
#define SYN_AST_HPP

#include <memory>
#include <string>
#include <vector>

struct SourceLocation {
    int line = 0;
    int column = 0;
};

struct Stmt;
using Program = std::vector<std::unique_ptr<Stmt>>;

struct Expr {
    virtual ~Expr() = default;

    SourceLocation location;
};

struct StringExpr : Expr {
    explicit StringExpr(std::string literal) : value(std::move(literal)) {}

    std::string value;
};

struct NumberExpr : Expr {
    explicit NumberExpr(double literal) : value(literal) {}

    double value;
};

struct IdentifierExpr : Expr {
    explicit IdentifierExpr(std::string identifier) : name(std::move(identifier)) {}

    std::string name;
};

struct BinaryExpr : Expr {
    BinaryExpr(std::unique_ptr<Expr> leftNode, std::string binaryOperator, std::unique_ptr<Expr> rightNode)
        : left(std::move(leftNode)),
          op(std::move(binaryOperator)),
          right(std::move(rightNode)) {}

    std::unique_ptr<Expr> left;
    std::string op;
    std::unique_ptr<Expr> right;
};

struct UnaryExpr : Expr {
    UnaryExpr(std::string unaryOperator, std::unique_ptr<Expr> operandNode)
        : op(std::move(unaryOperator)),
          operand(std::move(operandNode)) {}

    std::string op;
    std::unique_ptr<Expr> operand;
};

struct ArrayExpr : Expr {
    explicit ArrayExpr(std::vector<std::unique_ptr<Expr>> elementList)
        : elements(std::move(elementList)) {}

    std::vector<std::unique_ptr<Expr>> elements;
};

struct ObjectField {
    std::string key;
    std::unique_ptr<Expr> value;
};

struct AgentToolSpec {
    std::string name;
    std::string root;
    std::string prefix;
    std::string baseUrl;
};

struct ObjectExpr : Expr {
    explicit ObjectExpr(std::vector<ObjectField> fieldList)
        : fields(std::move(fieldList)) {}

    std::vector<ObjectField> fields;
};

struct IndexExpr : Expr {
    IndexExpr(std::unique_ptr<Expr> targetExpression, std::unique_ptr<Expr> indexExpression)
        : target(std::move(targetExpression)),
          index(std::move(indexExpression)) {}

    std::unique_ptr<Expr> target;
    std::unique_ptr<Expr> index;
};

struct MemberExpr : Expr {
    MemberExpr(std::unique_ptr<Expr> targetExpression, std::string memberName)
        : target(std::move(targetExpression)),
          member(std::move(memberName)) {}

    std::unique_ptr<Expr> target;
    std::string member;
};

struct CallExpr : Expr {
    CallExpr(std::string functionIdentifier, std::vector<std::unique_ptr<Expr>> argumentList)
        : name(std::move(functionIdentifier)), arguments(std::move(argumentList)) {}

    std::string name;
    std::vector<std::unique_ptr<Expr>> arguments;
};

struct MethodCallExpr : Expr {
    MethodCallExpr(
        std::unique_ptr<Expr> targetExpression,
        std::string methodName,
        std::vector<std::unique_ptr<Expr>> argumentList)
        : target(std::move(targetExpression)),
          method(std::move(methodName)),
          arguments(std::move(argumentList)) {}

    std::unique_ptr<Expr> target;
    std::string method;
    std::vector<std::unique_ptr<Expr>> arguments;
};

struct AIExpr : Expr {
    explicit AIExpr(std::unique_ptr<Expr> promptExpression)
        : prompt(std::move(promptExpression)) {}

    std::unique_ptr<Expr> prompt;
};

struct Stmt {
    virtual ~Stmt() = default;

    SourceLocation location;
};

struct PrintStmt : Stmt {
    explicit PrintStmt(std::unique_ptr<Expr> expressionNode)
        : expression(std::move(expressionNode)) {}

    std::unique_ptr<Expr> expression;
};

struct AssignmentStmt : Stmt {
    AssignmentStmt(std::string identifier, std::unique_ptr<Expr> expressionNode)
        : name(std::move(identifier)), expression(std::move(expressionNode)) {}

    std::string name;
    std::unique_ptr<Expr> expression;
};

struct IndexAssignmentStmt : Stmt {
    IndexAssignmentStmt(std::unique_ptr<Expr> targetExpression, std::unique_ptr<Expr> valueExpression)
        : target(std::move(targetExpression)),
          value(std::move(valueExpression)) {}

    std::unique_ptr<Expr> target;
    std::unique_ptr<Expr> value;
};

struct ExpressionStmt : Stmt {
    explicit ExpressionStmt(std::unique_ptr<Expr> expressionNode)
        : expression(std::move(expressionNode)) {}

    std::unique_ptr<Expr> expression;
};

struct FunctionStmt : Stmt {
    FunctionStmt(std::string identifier, std::vector<std::string> parameterList, Program functionBody)
        : name(std::move(identifier)),
          parameters(std::move(parameterList)),
          body(std::move(functionBody)) {}

    std::string name;
    std::vector<std::string> parameters;
    Program body;
};

struct IfStmt : Stmt {
    IfStmt(std::unique_ptr<Expr> conditionNode, Program thenBranchBody, Program elseBranchBody)
        : condition(std::move(conditionNode)),
          thenBranch(std::move(thenBranchBody)),
          elseBranch(std::move(elseBranchBody)) {}

    std::unique_ptr<Expr> condition;
    Program thenBranch;
    Program elseBranch;
};

struct LoopStmt : Stmt {
    LoopStmt(std::unique_ptr<Expr> countExpression, Program loopBody)
        : count(std::move(countExpression)),
          body(std::move(loopBody)) {}

    std::unique_ptr<Expr> count;
    Program body;
};

struct WhileStmt : Stmt {
    WhileStmt(std::unique_ptr<Expr> conditionNode, Program loopBody)
        : condition(std::move(conditionNode)),
          body(std::move(loopBody)) {}

    std::unique_ptr<Expr> condition;
    Program body;
};

struct ForStmt : Stmt {
    ForStmt(std::string iteratorIdentifier, std::unique_ptr<Expr> iterableExpression, Program loopBody)
        : iterator(std::move(iteratorIdentifier)),
          iterable(std::move(iterableExpression)),
          body(std::move(loopBody)) {}

    std::string iterator;
    std::unique_ptr<Expr> iterable;
    Program body;
};

struct ImportStmt : Stmt {
    explicit ImportStmt(std::string moduleIdentifier) : module(std::move(moduleIdentifier)) {}

    std::string module;
};

struct AgentStmt : Stmt {
    AgentStmt(
        std::string identifier,
        std::string agentRole,
        bool memoryFlag,
        std::string agentModel,
        double agentTemperature,
        std::string agentGoal,
        std::vector<AgentToolSpec> agentTools)
        : name(std::move(identifier)),
          role(std::move(agentRole)),
          memoryEnabled(memoryFlag),
          model(std::move(agentModel)),
          temperature(agentTemperature),
          goal(std::move(agentGoal)),
          tools(std::move(agentTools)) {}

    std::string name;
    std::string role;
    bool memoryEnabled;
    std::string model;
    double temperature;
    std::string goal;
    std::vector<AgentToolSpec> tools;
};

struct ReturnStmt : Stmt {
    explicit ReturnStmt(std::unique_ptr<Expr> expressionNode)
        : expression(std::move(expressionNode)) {}

    std::unique_ptr<Expr> expression;
};

struct BreakStmt : Stmt {};

struct ContinueStmt : Stmt {};

#endif
