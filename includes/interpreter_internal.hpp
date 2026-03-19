#ifndef SYN_INTERPRETER_INTERNAL_HPP
#define SYN_INTERPRETER_INTERNAL_HPP

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "ast.hpp"
#include "runtime_support.hpp"

namespace syn::interpreter_internal {

struct Value;
using ArrayValue = std::vector<Value>;
using ObjectValue = std::map<std::string, Value>;

struct Value : std::variant<std::string, double, ArrayValue, ObjectValue> {
    using std::variant<std::string, double, ArrayValue, ObjectValue>::variant;
};

struct Environment {
    explicit Environment(Environment* parentEnvironment = nullptr);

    struct AgentDefinition {
        struct ToolConfig {
            std::string name;
            std::string root;
            std::string prefix;
            std::string baseUrl;
        };

        std::string role;
        bool memoryEnabled = false;
        std::string model;
        double temperature = 0.7;
        std::string goal;
        std::vector<ToolConfig> tools;
        std::vector<std::string> history;
    };

    std::unordered_map<std::string, Value> variables;
    std::unordered_map<std::string, const FunctionStmt*> functions;
    std::unordered_map<std::string, AgentDefinition> agents;
    std::set<std::string> modules;
    Environment* parent = nullptr;

    Value getVariable(const std::string& name) const;
    Value& getVariableRef(const std::string& name);
    const FunctionStmt* getFunction(const std::string& name) const;
    AgentDefinition getAgent(const std::string& name) const;
    AgentDefinition& getAgentRef(const std::string& name);
    bool hasAgent(const std::string& name) const;
    bool hasModule(const std::string& name) const;
};

struct ReturnSignal {
    Value value;
};

struct BreakSignal {
    SourceLocation location;
};

struct ContinueSignal {
    SourceLocation location;
};

using HttpResponse = runtime_support::HttpResponse;

std::string formatSourceLocation(const SourceLocation& location);
bool runtimeMessageHasLocation(const std::string& message);
[[noreturn]] void throwRuntimeError(
    const std::string& message,
    const SourceLocation* location = nullptr);
[[noreturn]] void throwRuntimeError(
    const std::runtime_error& error,
    const SourceLocation* location = nullptr);

std::string valueToString(const Value& value);
std::string valueTypeName(const Value& value);
bool isTruthy(const Value& value);
double asNumber(const Value& value);
bool valuesEqual(const Value& left, const Value& right);
std::string asObjectKey(const Value& value);
std::string trimString(const std::string& input);
std::string lowerString(std::string input);
std::string upperString(std::string input);
std::filesystem::path resolvePath(const std::string& rawPath);
std::string readFileContents(const std::string& rawPath);
double writeFileContents(const std::string& rawPath, const std::string& content, bool append);
std::vector<std::string> splitLines(const std::string& content);
std::string executeCommandCapture(const std::string& command);
double executeCommandStatus(const std::string& command);
HttpResponse requestHttp(
    const std::string& method,
    const std::string& url,
    const std::optional<std::string>& body = std::nullopt,
    const std::optional<std::string>& contentType = std::nullopt,
    const std::optional<ObjectValue>& headersObject = std::nullopt);
std::string requestOllama(
    const std::string& prompt,
    const std::optional<std::string>& modelOverride = std::nullopt,
    const std::optional<double>& temperatureOverride = std::nullopt);
std::string requestAgent(const Environment::AgentDefinition& agent, const std::string& prompt);

Environment& incrementalEnvironment();
std::vector<std::filesystem::path>& executionDirectoryStack();
std::vector<std::shared_ptr<Program>>& retainedPrograms();
std::set<std::string>& loadedImports();
std::set<std::string>& activeImports();
std::vector<std::string>& cliArguments();
std::mt19937& randomEngine();
const std::filesystem::path& currentExecutionDirectory();
bool hasVariableInCurrentScope(const Environment& environment, const std::string& name);
bool agentHasTool(const Environment::AgentDefinition& agent, const std::string& toolName);
void requireAgentTool(const Environment::AgentDefinition& agent, const std::string& toolName);
const Environment::AgentDefinition::ToolConfig* findAgentTool(
    const Environment::AgentDefinition& agent,
    const std::string& toolName);
std::string applyAgentHttpBaseUrl(
    const Environment::AgentDefinition& agent,
    const std::string& url);
std::string applyAgentProcessPrefix(
    const Environment::AgentDefinition& agent,
    const std::string& command);
std::string applyAgentFsRoot(
    const Environment::AgentDefinition& agent,
    const std::string& path);

Value evaluate(const Expr& expression, Environment& environment);
Value evaluateBinaryExpression(const BinaryExpr& expression, Environment& environment);
Value evaluateUnaryExpression(const UnaryExpr& expression, Environment& environment);
Value evaluateArrayExpression(const ArrayExpr& expression, Environment& environment);
Value evaluateObjectExpression(const ObjectExpr& expression, Environment& environment);
Value evaluateMemberExpression(const MemberExpr& expression, Environment& environment);
Value evaluateIndexExpression(const IndexExpr& expression, Environment& environment);
Value& resolveAssignmentTarget(Expr& expression, Environment& environment);
void execute(const Stmt& statement, Environment& environment);
void executeBlock(const Program& statements, Environment& environment);
void executeProgram(const Program& program, Environment& environment);

std::optional<Value> tryEvaluateBuiltinCall(const CallExpr& expression, Environment& environment);
std::optional<Value> tryEvaluateAgentMethodCall(
    const MethodCallExpr& expression,
    Environment::AgentDefinition& agent,
    Environment& environment);

}  // namespace syn::interpreter_internal

#endif
