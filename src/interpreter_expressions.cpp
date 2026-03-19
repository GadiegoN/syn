#include "interpreter_internal.hpp"

#include <cmath>

namespace syn::interpreter_internal {

Value evaluateBinaryExpression(const BinaryExpr& expression, Environment& environment) {
    Value left = evaluate(*expression.left, environment);
    Value right = evaluate(*expression.right, environment);

    if (expression.op == "+") {
        if (std::holds_alternative<double>(left) && std::holds_alternative<double>(right)) {
            return std::get<double>(left) + std::get<double>(right);
        }

        return valueToString(left) + valueToString(right);
    }

    if (expression.op == "-") {
        return asNumber(left) - asNumber(right);
    }

    if (expression.op == "*") {
        return asNumber(left) * asNumber(right);
    }

    if (expression.op == "/") {
        const double divisor = asNumber(right);

        if (divisor == 0.0) {
            throwRuntimeError("Runtime error: division by zero.", &expression.location);
        }

        return asNumber(left) / divisor;
    }

    if (expression.op == "%") {
        const double divisor = asNumber(right);

        if (divisor == 0.0) {
            throwRuntimeError("Runtime error: modulo by zero.", &expression.location);
        }

        return std::fmod(asNumber(left), divisor);
    }

    if (expression.op == "==") {
        return valuesEqual(left, right) ? 1.0 : 0.0;
    }

    if (expression.op == "!=") {
        return valuesEqual(left, right) ? 0.0 : 1.0;
    }

    if (expression.op == "<") {
        if (std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right)) {
            return std::get<std::string>(left) < std::get<std::string>(right) ? 1.0 : 0.0;
        }

        return asNumber(left) < asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == "<=") {
        if (std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right)) {
            return std::get<std::string>(left) <= std::get<std::string>(right) ? 1.0 : 0.0;
        }

        return asNumber(left) <= asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == ">") {
        if (std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right)) {
            return std::get<std::string>(left) > std::get<std::string>(right) ? 1.0 : 0.0;
        }

        return asNumber(left) > asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == ">=") {
        if (std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right)) {
            return std::get<std::string>(left) >= std::get<std::string>(right) ? 1.0 : 0.0;
        }

        return asNumber(left) >= asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == "and") {
        return (isTruthy(left) && isTruthy(right)) ? 1.0 : 0.0;
    }

    if (expression.op == "or") {
        return (isTruthy(left) || isTruthy(right)) ? 1.0 : 0.0;
    }

    throwRuntimeError("Runtime error: unsupported operator '" + expression.op + "'.", &expression.location);
}

Value evaluateUnaryExpression(const UnaryExpr& expression, Environment& environment) {
    Value operand = evaluate(*expression.operand, environment);

    if (expression.op == "-") {
        return -asNumber(operand);
    }

    if (expression.op == "!") {
        return isTruthy(operand) ? 0.0 : 1.0;
    }

    throwRuntimeError("Runtime error: unsupported unary operator '" + expression.op + "'.", &expression.location);
}

Value evaluateArrayExpression(const ArrayExpr& expression, Environment& environment) {
    ArrayValue elements;

    for (const auto& element : expression.elements) {
        elements.push_back(evaluate(*element, environment));
    }

    return elements;
}

Value evaluateObjectExpression(const ObjectExpr& expression, Environment& environment) {
    ObjectValue fields;

    for (const auto& field : expression.fields) {
        fields[field.key] = evaluate(*field.value, environment);
    }

    return fields;
}

Value evaluateMemberExpression(const MemberExpr& expression, Environment& environment) {
    if (const auto* identifierExpr = dynamic_cast<const IdentifierExpr*>(expression.target.get())) {
        if (environment.hasAgent(identifierExpr->name)) {
            const Environment::AgentDefinition agent = environment.getAgent(identifierExpr->name);

            if (expression.member == "role") {
                return agent.role;
            }

            if (expression.member == "memory") {
                return agent.memoryEnabled ? 1.0 : 0.0;
            }

            if (expression.member == "model") {
                return agent.model;
            }

            if (expression.member == "temperature") {
                return agent.temperature;
            }

            if (expression.member == "goal") {
                return agent.goal;
            }

            if (expression.member == "tools") {
                ArrayValue tools;

                for (const auto& tool : agent.tools) {
                    tools.push_back(tool.name);
                }

                return tools;
            }
        }
    }

    Value target = evaluate(*expression.target, environment);
    const auto* objectValue = std::get_if<ObjectValue>(&target);

    if (objectValue == nullptr) {
        throwRuntimeError("Runtime error: member access expects an object or agent.", &expression.location);
    }

    auto found = objectValue->find(expression.member);

    if (found == objectValue->end()) {
        throwRuntimeError("Runtime error: object key '" + expression.member + "' not found.", &expression.location);
    }

    return found->second;
}

Value evaluateIndexExpression(const IndexExpr& expression, Environment& environment) {
    Value target = evaluate(*expression.target, environment);
    Value index = evaluate(*expression.index, environment);

    if (const auto* arrayValue = std::get_if<ArrayValue>(&target)) {
        const int position = static_cast<int>(asNumber(index));

        if (position < 0 || position >= static_cast<int>(arrayValue->size())) {
            throwRuntimeError("Runtime error: array index out of range.", &expression.location);
        }

        return (*arrayValue)[position];
    }

    if (const auto* objectValue = std::get_if<ObjectValue>(&target)) {
        const std::string key = asObjectKey(index);
        auto found = objectValue->find(key);

        if (found == objectValue->end()) {
            throwRuntimeError("Runtime error: object key '" + key + "' not found.", &expression.location);
        }

        return found->second;
    }

    throwRuntimeError("Runtime error: index target is not an array or object.", &expression.location);
}

Value& resolveAssignmentTarget(Expr& expression, Environment& environment) {
    if (auto* identifierExpr = dynamic_cast<IdentifierExpr*>(&expression)) {
        return environment.getVariableRef(identifierExpr->name);
    }

    if (auto* indexExpr = dynamic_cast<IndexExpr*>(&expression)) {
        Value& target = resolveAssignmentTarget(*indexExpr->target, environment);
        Value index = evaluate(*indexExpr->index, environment);

        if (auto* arrayValue = std::get_if<ArrayValue>(&target)) {
            const int position = static_cast<int>(asNumber(index));

            if (position < 0 || position >= static_cast<int>(arrayValue->size())) {
                throwRuntimeError("Runtime error: array index out of range.", &expression.location);
            }

            return (*arrayValue)[position];
        }

        if (auto* objectValue = std::get_if<ObjectValue>(&target)) {
            return (*objectValue)[asObjectKey(index)];
        }

        throwRuntimeError("Runtime error: index target is not an array or object.", &expression.location);
    }

    throwRuntimeError("Runtime error: invalid assignment target.", &expression.location);
}

}  // namespace syn::interpreter_internal
