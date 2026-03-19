#include "interpreter.hpp"

#include <filesystem>
#include <fstream>
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <map>
#include <set>
#include <thread>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <chrono>
#include <cmath>
#include <random>
#include <unordered_map>
#include <variant>
#include <vector>

#include "lexer.hpp"
#include "parser.hpp"
#include "runtime_support.hpp"

namespace {

struct Value;
using ArrayValue = std::vector<Value>;
using ObjectValue = std::map<std::string, Value>;
struct Value : std::variant<std::string, double, ArrayValue, ObjectValue> {
    using std::variant<std::string, double, ArrayValue, ObjectValue>::variant;
};

constexpr const char* kAiModuleName = "ai";
constexpr const char* kDefaultOllamaModel = "llama3.2";
constexpr const char* kLenFunctionName = "len";
constexpr const char* kPushFunctionName = "push";
constexpr const char* kPopFunctionName = "pop";
constexpr const char* kKeysFunctionName = "keys";
constexpr const char* kValuesFunctionName = "values";
constexpr const char* kStrFunctionName = "str";
constexpr const char* kNumFunctionName = "num";
constexpr const char* kContainsFunctionName = "contains";
constexpr const char* kStartsWithFunctionName = "starts_with";
constexpr const char* kEndsWithFunctionName = "ends_with";
constexpr const char* kSplitFunctionName = "split";
constexpr const char* kJoinFunctionName = "join";
constexpr const char* kReplaceFunctionName = "replace";
constexpr const char* kTrimFunctionName = "trim";
constexpr const char* kLowerFunctionName = "lower";
constexpr const char* kUpperFunctionName = "upper";
constexpr const char* kReadFileFunctionName = "read_file";
constexpr const char* kWriteFileFunctionName = "write_file";
constexpr const char* kAppendFileFunctionName = "append_file";
constexpr const char* kExistsFunctionName = "exists";
constexpr const char* kDeleteFileFunctionName = "delete_file";
constexpr const char* kListDirFunctionName = "list_dir";
constexpr const char* kMkdirFunctionName = "mkdir";
constexpr const char* kIsFileFunctionName = "is_file";
constexpr const char* kIsDirFunctionName = "is_dir";
constexpr const char* kCopyFileFunctionName = "copy_file";
constexpr const char* kMoveFileFunctionName = "move_file";
constexpr const char* kPathJoinFunctionName = "path_join";
constexpr const char* kFilenameFunctionName = "filename";
constexpr const char* kParentDirFunctionName = "parent_dir";
constexpr const char* kEnvFunctionName = "env";
constexpr const char* kCwdFunctionName = "cwd";
constexpr const char* kArgsFunctionName = "args";
constexpr const char* kTimeFunctionName = "time";
constexpr const char* kSleepFunctionName = "sleep";
constexpr const char* kRandFunctionName = "rand";
constexpr const char* kRandIntFunctionName = "rand_int";
constexpr const char* kInputFunctionName = "input";
constexpr const char* kHttpGetFunctionName = "http_get";
constexpr const char* kHttpPostFunctionName = "http_post";
constexpr const char* kHttpRequestFunctionName = "http_request";
constexpr const char* kExecFunctionName = "exec";
constexpr const char* kRunFunctionName = "run";

struct Environment {
    explicit Environment(Environment* parentEnvironment = nullptr)
        : parent(parentEnvironment) {}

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
    Environment* parent;

    Value getVariable(const std::string& name) const {
        auto found = variables.find(name);

        if (found != variables.end()) {
            return found->second;
        }

        if (parent != nullptr) {
            return parent->getVariable(name);
        }

        throw std::runtime_error("Runtime error: undefined variable '" + name + "'.");
    }

    Value& getVariableRef(const std::string& name) {
        auto found = variables.find(name);

        if (found != variables.end()) {
            return found->second;
        }

        if (parent != nullptr) {
            return parent->getVariableRef(name);
        }

        throw std::runtime_error("Runtime error: undefined variable '" + name + "'.");
    }

    const FunctionStmt* getFunction(const std::string& name) const {
        auto found = functions.find(name);

        if (found != functions.end()) {
            return found->second;
        }

        if (parent != nullptr) {
            return parent->getFunction(name);
        }

        throw std::runtime_error("Runtime error: undefined function '" + name + "'.");
    }

    AgentDefinition getAgent(const std::string& name) const {
        auto found = agents.find(name);

        if (found != agents.end()) {
            return found->second;
        }

        if (parent != nullptr) {
            return parent->getAgent(name);
        }

        throw std::runtime_error("Runtime error: undefined agent '" + name + "'.");
    }

    AgentDefinition& getAgentRef(const std::string& name) {
        auto found = agents.find(name);

        if (found != agents.end()) {
            return found->second;
        }

        if (parent != nullptr) {
            return parent->getAgentRef(name);
        }

        throw std::runtime_error("Runtime error: undefined agent '" + name + "'.");
    }

    bool hasAgent(const std::string& name) const {
        if (agents.find(name) != agents.end()) {
            return true;
        }

        if (parent != nullptr) {
            return parent->hasAgent(name);
        }

        return false;
    }

    bool hasModule(const std::string& name) const {
        if (modules.find(name) != modules.end()) {
            return true;
        }

        if (parent != nullptr) {
            return parent->hasModule(name);
        }

        return false;
    }
};

struct ReturnSignal {
    Value value;
};

struct BreakSignal {};

struct ContinueSignal {};
using HttpResponse = runtime_support::HttpResponse;

std::string valueToString(const Value& value) {
    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        return *stringValue;
    }

    if (const auto* numberValue = std::get_if<double>(&value)) {
        std::ostringstream output;
        output << std::setprecision(15) << *numberValue;
        return output.str();
    }

    if (const auto* arrayValue = std::get_if<ArrayValue>(&value)) {
        std::string output = "[";

        for (std::size_t index = 0; index < arrayValue->size(); index++) {
            if (index > 0) {
                output += ", ";
            }

            output += valueToString((*arrayValue)[index]);
        }

        output += "]";
        return output;
    }

    if (const auto* objectValue = std::get_if<ObjectValue>(&value)) {
        std::string output = "{";
        std::size_t index = 0;

        for (const auto& [key, fieldValue] : *objectValue) {
            if (index > 0) {
                output += ", ";
            }

            output += "\"" + key + "\": " + valueToString(fieldValue);
            index++;
        }

        output += "}";
        return output;
    }

    throw std::runtime_error("Runtime error: unsupported value.");
}

HttpResponse requestHttp(
    const std::string& method,
    const std::string& url,
    const std::optional<std::string>& body = std::nullopt,
    const std::optional<std::string>& contentType = std::nullopt,
    const std::optional<ObjectValue>& headersObject = std::nullopt) {
    std::vector<std::pair<std::string, std::string>> headers;

    if (headersObject.has_value()) {
        for (const auto& [name, value] : *headersObject) {
            headers.push_back({name, valueToString(value)});
        }
    }

    return runtime_support::requestHttp(method, url, body, contentType, headers);
}

std::string requestOllama(
    const std::string& prompt,
    const std::optional<std::string>& modelOverride = std::nullopt,
    const std::optional<double>& temperatureOverride = std::nullopt) {
    return runtime_support::requestOllama(prompt, modelOverride, temperatureOverride);
}

std::string requestAgent(const Environment::AgentDefinition& agent, const std::string& prompt) {
    std::string composedPrompt = "You are acting as: " + agent.role;

    if (!agent.goal.empty()) {
        composedPrompt += "\nGoal: " + agent.goal;
    }

    if (!agent.tools.empty()) {
        composedPrompt += "\nEnabled tools:";

        for (const auto& tool : agent.tools) {
            composedPrompt += "\n- " + tool.name;
        }
    }

    if (agent.memoryEnabled && !agent.history.empty()) {
        composedPrompt += "\n\nConversation memory:";

        for (const std::string& entry : agent.history) {
            composedPrompt += "\n" + entry;
        }
    }

    composedPrompt += "\n\nUser request: " + prompt;
    const std::optional<std::string> modelOverride =
        agent.model.empty() ? std::nullopt : std::make_optional(agent.model);
    return requestOllama(composedPrompt, modelOverride, agent.temperature);
}

std::string valueTypeName(const Value& value) {
    if (std::holds_alternative<std::string>(value)) {
        return "string";
    }

    if (std::holds_alternative<double>(value)) {
        return "number";
    }

    if (std::holds_alternative<ArrayValue>(value)) {
        return "array";
    }

    if (std::holds_alternative<ObjectValue>(value)) {
        return "object";
    }

    return "unknown";
}

bool isTruthy(const Value& value) {
    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        return !stringValue->empty();
    }

    if (const auto* numberValue = std::get_if<double>(&value)) {
        return *numberValue != 0.0;
    }

    if (const auto* arrayValue = std::get_if<ArrayValue>(&value)) {
        return !arrayValue->empty();
    }

    if (const auto* objectValue = std::get_if<ObjectValue>(&value)) {
        return !objectValue->empty();
    }

    throw std::runtime_error("Runtime error: unsupported truthy value.");
}

double asNumber(const Value& value) {
    if (const auto* numberValue = std::get_if<double>(&value)) {
        return *numberValue;
    }

    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        char* end = nullptr;
        const double result = std::strtod(stringValue->c_str(), &end);

        if (end != stringValue->c_str() && end != nullptr && *end == '\0') {
            return result;
        }
    }

    throw std::runtime_error(
        "Runtime error: expected a number, got " + valueTypeName(value) + ".");
}

bool valuesEqual(const Value& left, const Value& right) {
    if (left.index() != right.index()) {
        return false;
    }

    if (const auto* leftString = std::get_if<std::string>(&left)) {
        return *leftString == std::get<std::string>(right);
    }

    if (const auto* leftNumber = std::get_if<double>(&left)) {
        return *leftNumber == std::get<double>(right);
    }

    if (const auto* leftArray = std::get_if<ArrayValue>(&left)) {
        const auto& rightArray = std::get<ArrayValue>(right);

        if (leftArray->size() != rightArray.size()) {
            return false;
        }

        for (std::size_t index = 0; index < leftArray->size(); index++) {
            if (!valuesEqual((*leftArray)[index], rightArray[index])) {
                return false;
            }
        }

        return true;
    }

    if (const auto* leftObject = std::get_if<ObjectValue>(&left)) {
        const auto& rightObject = std::get<ObjectValue>(right);

        if (leftObject->size() != rightObject.size()) {
            return false;
        }

        for (const auto& [key, value] : *leftObject) {
            auto found = rightObject.find(key);

            if (found == rightObject.end() || !valuesEqual(value, found->second)) {
                return false;
            }
        }

        return true;
    }

    return false;
}

bool hasVariableInCurrentScope(const Environment& environment, const std::string& name) {
    return environment.variables.find(name) != environment.variables.end();
}

Value evaluate(const Expr& expression, Environment& environment);
Value& resolveAssignmentTarget(Expr& expression, Environment& environment);
void execute(const Stmt& statement, Environment& environment);

std::string asObjectKey(const Value& value) {
    if (const auto* stringValue = std::get_if<std::string>(&value)) {
        return *stringValue;
    }

    throw std::runtime_error("Runtime error: object index must be a string.");
}

std::string trimString(const std::string& input) {
    return runtime_support::trimString(input);
}

std::string lowerString(std::string input) {
    return runtime_support::lowerString(std::move(input));
}

std::string upperString(std::string input) {
    return runtime_support::upperString(std::move(input));
}

Environment& incrementalEnvironment() {
    static Environment environment;
    return environment;
}

std::vector<std::filesystem::path>& executionDirectoryStack() {
    static std::vector<std::filesystem::path> directories = {std::filesystem::current_path()};
    return directories;
}

std::vector<std::shared_ptr<Program>>& retainedPrograms() {
    static std::vector<std::shared_ptr<Program>> programs;
    return programs;
}

std::set<std::string>& loadedImports() {
    static std::set<std::string> imports;
    return imports;
}

std::set<std::string>& activeImports() {
    static std::set<std::string> imports;
    return imports;
}

std::vector<std::string>& cliArguments() {
    static std::vector<std::string> arguments;
    return arguments;
}

std::mt19937& randomEngine() {
    static std::mt19937 engine(std::random_device{}());
    return engine;
}

const std::filesystem::path& currentExecutionDirectory() {
    return executionDirectoryStack().back();
}

std::filesystem::path resolvePath(const std::string& rawPath) {
    return runtime_support::resolvePath(currentExecutionDirectory(), rawPath);
}

std::string readFileContents(const std::string& rawPath) {
    return runtime_support::readFileContents(currentExecutionDirectory(), rawPath);
}

double writeFileContents(const std::string& rawPath, const std::string& content, bool append) {
    return runtime_support::writeFileContents(
        currentExecutionDirectory(),
        rawPath,
        content,
        append);
}

std::vector<std::string> splitLines(const std::string& content) {
    return runtime_support::splitLines(content);
}

bool agentHasTool(const Environment::AgentDefinition& agent, const std::string& toolName) {
    return std::find_if(
               agent.tools.begin(),
               agent.tools.end(),
               [&](const auto& tool) { return tool.name == toolName; }) != agent.tools.end();
}

void requireAgentTool(const Environment::AgentDefinition& agent, const std::string& toolName) {
    if (!agentHasTool(agent, toolName)) {
        throw std::runtime_error(
            "Runtime error: agent does not have tool '" + toolName + "' enabled.");
    }
}

const Environment::AgentDefinition::ToolConfig* findAgentTool(
    const Environment::AgentDefinition& agent,
    const std::string& toolName) {
    auto found = std::find_if(
        agent.tools.begin(),
        agent.tools.end(),
        [&](const auto& tool) { return tool.name == toolName; });

    if (found == agent.tools.end()) {
        return nullptr;
    }

    return &(*found);
}

std::string applyAgentHttpBaseUrl(
    const Environment::AgentDefinition& agent,
    const std::string& url) {
    const auto* tool = findAgentTool(agent, "http");

    if (tool == nullptr || tool->baseUrl.empty()) {
        return url;
    }

    if (url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0) {
        return url;
    }

    if (!tool->baseUrl.empty() && tool->baseUrl.back() == '/' && !url.empty() && url.front() == '/') {
        return tool->baseUrl.substr(0, tool->baseUrl.size() - 1) + url;
    }

    if (!tool->baseUrl.empty() && tool->baseUrl.back() != '/' && !url.empty() && url.front() != '/') {
        return tool->baseUrl + "/" + url;
    }

    return tool->baseUrl + url;
}

std::string applyAgentProcessPrefix(
    const Environment::AgentDefinition& agent,
    const std::string& command) {
    const auto* tool = findAgentTool(agent, "process");

    if (tool == nullptr || tool->prefix.empty()) {
        return command;
    }

    return tool->prefix + " " + command;
}

std::string applyAgentFsRoot(
    const Environment::AgentDefinition& agent,
    const std::string& path) {
    const auto* tool = findAgentTool(agent, "fs");

    if (tool == nullptr || tool->root.empty()) {
        return path;
    }

    return (std::filesystem::path(tool->root) / path).string();
}

std::string executeCommandCapture(const std::string& command) {
    return runtime_support::executeCommandCapture(command);
}

double executeCommandStatus(const std::string& command) {
    return runtime_support::executeCommandStatus(command);
}

void executeProgram(const Program& program, Environment& environment) {
    for (const auto& statement : program) {
        execute(*statement, environment);
    }
}

void executeImportedModule(const std::filesystem::path& filePath, Environment& environment) {
    const std::string normalized = std::filesystem::weakly_canonical(filePath).string();

    if (loadedImports().find(normalized) != loadedImports().end()) {
        return;
    }

    if (activeImports().find(normalized) != activeImports().end()) {
        throw std::runtime_error("Runtime error: circular import detected for '" + normalized + "'.");
    }

    std::ifstream input(filePath);

    if (!input.is_open()) {
        throw std::runtime_error("Runtime error: could not open module '" + filePath.string() + "'.");
    }

    std::stringstream buffer;
    buffer << input.rdbuf();

    activeImports().insert(normalized);
    executionDirectoryStack().push_back(filePath.parent_path());

    try {
        std::vector<Token> tokens = tokenize(buffer.str());
        std::shared_ptr<Program> program = std::make_shared<Program>(parse(tokens));
        retainedPrograms().push_back(program);
        executeProgram(*program, environment);
        loadedImports().insert(normalized);
        activeImports().erase(normalized);
        executionDirectoryStack().pop_back();
    } catch (...) {
        activeImports().erase(normalized);
        executionDirectoryStack().pop_back();
        throw;
    }
}

void executeBlock(const Program& statements, Environment& environment) {
    for (const auto& statement : statements) {
        execute(*statement, environment);
    }
}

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
            throw std::runtime_error("Runtime error: division by zero.");
        }

        return asNumber(left) / divisor;
    }

    if (expression.op == "%") {
        const double divisor = asNumber(right);

        if (divisor == 0.0) {
            throw std::runtime_error("Runtime error: modulo by zero.");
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

    throw std::runtime_error("Runtime error: unsupported operator '" + expression.op + "'.");
}

Value evaluateUnaryExpression(const UnaryExpr& expression, Environment& environment) {
    Value operand = evaluate(*expression.operand, environment);

    if (expression.op == "-") {
        return -asNumber(operand);
    }

    if (expression.op == "!") {
        return isTruthy(operand) ? 0.0 : 1.0;
    }

    throw std::runtime_error("Runtime error: unsupported unary operator '" + expression.op + "'.");
}

Value evaluateCallExpression(const CallExpr& expression, Environment& environment) {
    if (expression.name == kLenFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'len' expected 1 argument.");
        }

        Value value = evaluate(*expression.arguments[0], environment);

        if (const auto* stringValue = std::get_if<std::string>(&value)) {
            return static_cast<double>(stringValue->size());
        }

        if (const auto* arrayValue = std::get_if<ArrayValue>(&value)) {
            return static_cast<double>(arrayValue->size());
        }

        if (const auto* objectValue = std::get_if<ObjectValue>(&value)) {
            return static_cast<double>(objectValue->size());
        }

        throw std::runtime_error("Runtime error: len expects a string, array, or object.");
    }

    if (expression.name == kPushFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'push' expected 2 arguments.");
        }

        Value& target = resolveAssignmentTarget(*expression.arguments[0], environment);
        auto* arrayValue = std::get_if<ArrayValue>(&target);

        if (arrayValue == nullptr) {
            throw std::runtime_error("Runtime error: push expects an array target.");
        }

        arrayValue->push_back(evaluate(*expression.arguments[1], environment));
        return static_cast<double>(arrayValue->size());
    }

    if (expression.name == kPopFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'pop' expected 1 argument.");
        }

        Value& target = resolveAssignmentTarget(*expression.arguments[0], environment);
        auto* arrayValue = std::get_if<ArrayValue>(&target);

        if (arrayValue == nullptr) {
            throw std::runtime_error("Runtime error: pop expects an array target.");
        }

        if (arrayValue->empty()) {
            throw std::runtime_error("Runtime error: pop cannot be used on an empty array.");
        }

        Value value = arrayValue->back();
        arrayValue->pop_back();
        return value;
    }

    if (expression.name == kKeysFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'keys' expected 1 argument.");
        }

        Value value = evaluate(*expression.arguments[0], environment);
        const auto* objectValue = std::get_if<ObjectValue>(&value);

        if (objectValue == nullptr) {
            throw std::runtime_error("Runtime error: keys expects an object.");
        }

        ArrayValue keys;

        for (const auto& [key, fieldValue] : *objectValue) {
            keys.push_back(key);
        }

        return keys;
    }

    if (expression.name == kValuesFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'values' expected 1 argument.");
        }

        Value value = evaluate(*expression.arguments[0], environment);
        const auto* objectValue = std::get_if<ObjectValue>(&value);

        if (objectValue == nullptr) {
            throw std::runtime_error("Runtime error: values expects an object.");
        }

        ArrayValue values;

        for (const auto& [key, fieldValue] : *objectValue) {
            values.push_back(fieldValue);
        }

        return values;
    }

    if (expression.name == kStrFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'str' expected 1 argument.");
        }

        return valueToString(evaluate(*expression.arguments[0], environment));
    }

    if (expression.name == kNumFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'num' expected 1 argument.");
        }

        Value value = evaluate(*expression.arguments[0], environment);

        if (const auto* numberValue = std::get_if<double>(&value)) {
            return *numberValue;
        }

        if (const auto* stringValue = std::get_if<std::string>(&value)) {
            char* end = nullptr;
            const double result = std::strtod(stringValue->c_str(), &end);

            if (end == stringValue->c_str() || (end != nullptr && *end != '\0')) {
                throw std::runtime_error("Runtime error: num could not parse '" + *stringValue + "'.");
            }

            return result;
        }

        throw std::runtime_error("Runtime error: num expects a string or number.");
    }

    if (expression.name == kContainsFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'contains' expected 2 arguments.");
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string fragment = valueToString(evaluate(*expression.arguments[1], environment));
        return text.find(fragment) != std::string::npos ? 1.0 : 0.0;
    }

    if (expression.name == kStartsWithFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'starts_with' expected 2 arguments.");
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string prefix = valueToString(evaluate(*expression.arguments[1], environment));
        return text.rfind(prefix, 0) == 0 ? 1.0 : 0.0;
    }

    if (expression.name == kEndsWithFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'ends_with' expected 2 arguments.");
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string suffix = valueToString(evaluate(*expression.arguments[1], environment));

        if (suffix.size() > text.size()) {
            return 0.0;
        }

        return text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0 ? 1.0 : 0.0;
    }

    if (expression.name == kSplitFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'split' expected 2 arguments.");
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string separator = valueToString(evaluate(*expression.arguments[1], environment));

        if (separator.empty()) {
            throw std::runtime_error("Runtime error: split separator cannot be empty.");
        }

        ArrayValue parts;
        std::size_t start = 0;

        while (true) {
            const std::size_t found = text.find(separator, start);

            if (found == std::string::npos) {
                parts.push_back(text.substr(start));
                break;
            }

            parts.push_back(text.substr(start, found - start));
            start = found + separator.size();
        }

        return parts;
    }

    if (expression.name == kJoinFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'join' expected 2 arguments.");
        }

        Value value = evaluate(*expression.arguments[0], environment);
        const auto* arrayValue = std::get_if<ArrayValue>(&value);

        if (arrayValue == nullptr) {
            throw std::runtime_error("Runtime error: join expects an array as first argument.");
        }

        const std::string separator = valueToString(evaluate(*expression.arguments[1], environment));
        std::string result;

        for (std::size_t index = 0; index < arrayValue->size(); index++) {
            if (index > 0) {
                result += separator;
            }

            result += valueToString((*arrayValue)[index]);
        }

        return result;
    }

    if (expression.name == kReplaceFunctionName) {
        if (expression.arguments.size() != 3) {
            throw std::runtime_error("Runtime error: function 'replace' expected 3 arguments.");
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string search = valueToString(evaluate(*expression.arguments[1], environment));
        const std::string replacement =
            valueToString(evaluate(*expression.arguments[2], environment));

        if (search.empty()) {
            throw std::runtime_error("Runtime error: replace search cannot be empty.");
        }

        std::string result = text;
        std::size_t position = 0;

        while ((position = result.find(search, position)) != std::string::npos) {
            result.replace(position, search.size(), replacement);
            position += replacement.size();
        }

        return result;
    }

    if (expression.name == kTrimFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'trim' expected 1 argument.");
        }

        return trimString(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    if (expression.name == kLowerFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'lower' expected 1 argument.");
        }

        return lowerString(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    if (expression.name == kUpperFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'upper' expected 1 argument.");
        }

        return upperString(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    if (expression.name == kReadFileFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'read_file' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return readFileContents(rawPath);
    }

    if (expression.name == kWriteFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'write_file' expected 2 arguments.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string content = valueToString(evaluate(*expression.arguments[1], environment));
        return writeFileContents(rawPath, content, false);
    }

    if (expression.name == kAppendFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'append_file' expected 2 arguments.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string content = valueToString(evaluate(*expression.arguments[1], environment));
        return writeFileContents(rawPath, content, true);
    }

    if (expression.name == kExistsFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'exists' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::exists(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kDeleteFileFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'delete_file' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::remove(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kListDirFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'list_dir' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        const std::filesystem::path directory = resolvePath(rawPath);

        if (!std::filesystem::exists(directory)) {
            throw std::runtime_error("Runtime error: directory '" + rawPath + "' does not exist.");
        }

        if (!std::filesystem::is_directory(directory)) {
            throw std::runtime_error("Runtime error: path '" + rawPath + "' is not a directory.");
        }

        ArrayValue entries;

        for (const auto& entry : std::filesystem::directory_iterator(directory)) {
            entries.push_back(entry.path().filename().string());
        }

        return entries;
    }

    if (expression.name == kMkdirFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'mkdir' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::create_directories(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kIsFileFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'is_file' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::is_regular_file(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kIsDirFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'is_dir' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::is_directory(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kCopyFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'copy_file' expected 2 arguments.");
        }

        const std::string from = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string to = valueToString(evaluate(*expression.arguments[1], environment));
        std::filesystem::copy_file(
            resolvePath(from),
            resolvePath(to),
            std::filesystem::copy_options::overwrite_existing);
        return 1.0;
    }

    if (expression.name == kMoveFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'move_file' expected 2 arguments.");
        }

        const std::string from = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string to = valueToString(evaluate(*expression.arguments[1], environment));
        std::filesystem::rename(resolvePath(from), resolvePath(to));
        return 1.0;
    }

    if (expression.name == kPathJoinFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'path_join' expected 2 arguments.");
        }

        const std::string left = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string right = valueToString(evaluate(*expression.arguments[1], environment));
        return (std::filesystem::path(left) / right).string();
    }

    if (expression.name == kFilenameFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'filename' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::path(rawPath).filename().string();
    }

    if (expression.name == kParentDirFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'parent_dir' expected 1 argument.");
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::path(rawPath).parent_path().string();
    }

    if (expression.name == kEnvFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'env' expected 1 argument.");
        }

        const std::string name = valueToString(evaluate(*expression.arguments[0], environment));
        const char* value = std::getenv(name.c_str());
        return value != nullptr ? std::string(value) : std::string("");
    }

    if (expression.name == kCwdFunctionName) {
        if (!expression.arguments.empty()) {
            throw std::runtime_error("Runtime error: function 'cwd' expected 0 arguments.");
        }

        return currentExecutionDirectory().string();
    }

    if (expression.name == kArgsFunctionName) {
        if (!expression.arguments.empty()) {
            throw std::runtime_error("Runtime error: function 'args' expected 0 arguments.");
        }

        ArrayValue values;

        for (const std::string& argument : cliArguments()) {
            values.push_back(argument);
        }

        return values;
    }

    if (expression.name == kTimeFunctionName) {
        if (!expression.arguments.empty()) {
            throw std::runtime_error("Runtime error: function 'time' expected 0 arguments.");
        }

        const auto now = std::chrono::system_clock::now();
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
            now.time_since_epoch());
        return static_cast<double>(seconds.count());
    }

    if (expression.name == kSleepFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'sleep' expected 1 argument.");
        }

        const double milliseconds = asNumber(evaluate(*expression.arguments[0], environment));

        if (milliseconds < 0) {
            throw std::runtime_error("Runtime error: sleep duration cannot be negative.");
        }

        std::this_thread::sleep_for(
            std::chrono::milliseconds(static_cast<int>(milliseconds)));
        return 0.0;
    }

    if (expression.name == kRandFunctionName) {
        if (!expression.arguments.empty()) {
            throw std::runtime_error("Runtime error: function 'rand' expected 0 arguments.");
        }

        std::uniform_real_distribution<double> distribution(0.0, 1.0);
        return distribution(randomEngine());
    }

    if (expression.name == kRandIntFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'rand_int' expected 2 arguments.");
        }

        const int minimum = static_cast<int>(asNumber(evaluate(*expression.arguments[0], environment)));
        const int maximum = static_cast<int>(asNumber(evaluate(*expression.arguments[1], environment)));

        if (minimum > maximum) {
            throw std::runtime_error("Runtime error: rand_int expected min <= max.");
        }

        std::uniform_int_distribution<int> distribution(minimum, maximum);
        return static_cast<double>(distribution(randomEngine()));
    }

    if (expression.name == kInputFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'input' expected 1 argument.");
        }

        const std::string prompt = valueToString(evaluate(*expression.arguments[0], environment));
        std::cout << prompt;
        std::string line;
        std::getline(std::cin, line);
        return line;
    }

    if (expression.name == kHttpGetFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'http_get' expected 1 argument.");
        }

        const std::string url = valueToString(evaluate(*expression.arguments[0], environment));
        const HttpResponse response = requestHttp("GET", url);

        if (response.statusCode < 200 || response.statusCode >= 300) {
            throw std::runtime_error(
                "Runtime error: HTTP GET failed with status " + std::to_string(response.statusCode) + ".");
        }

        return response.body;
    }

    if (expression.name == kHttpPostFunctionName) {
        if (expression.arguments.size() != 2) {
            throw std::runtime_error("Runtime error: function 'http_post' expected 2 arguments.");
        }

        const std::string url = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string body = valueToString(evaluate(*expression.arguments[1], environment));
        const HttpResponse response = requestHttp("POST", url, body, "application/json");

        if (response.statusCode < 200 || response.statusCode >= 300) {
            throw std::runtime_error(
                "Runtime error: HTTP POST failed with status " + std::to_string(response.statusCode) + ".");
        }

        return response.body;
    }

    if (expression.name == kHttpRequestFunctionName) {
        if (expression.arguments.size() != 3 && expression.arguments.size() != 4) {
            throw std::runtime_error("Runtime error: function 'http_request' expected 3 or 4 arguments.");
        }

        const std::string method = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string url = valueToString(evaluate(*expression.arguments[1], environment));
        const std::string body = valueToString(evaluate(*expression.arguments[2], environment));
        std::optional<ObjectValue> headers;

        if (expression.arguments.size() == 4) {
            Value headersValue = evaluate(*expression.arguments[3], environment);
            const auto* objectValue = std::get_if<ObjectValue>(&headersValue);

            if (objectValue == nullptr) {
                throw std::runtime_error(
                    "Runtime error: http_request headers must be an object.");
            }

            headers = *objectValue;
        }

        const HttpResponse response = requestHttp(method, url, body, "application/json", headers);

        ObjectValue result;
        result["status"] = static_cast<double>(response.statusCode);
        result["body"] = response.body;
        return result;
    }

    if (expression.name == kExecFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'exec' expected 1 argument.");
        }

        const std::string command = valueToString(evaluate(*expression.arguments[0], environment));
        return executeCommandCapture(command);
    }

    if (expression.name == kRunFunctionName) {
        if (expression.arguments.size() != 1) {
            throw std::runtime_error("Runtime error: function 'run' expected 1 argument.");
        }

        const std::string command = valueToString(evaluate(*expression.arguments[0], environment));
        return executeCommandStatus(command);
    }

    const FunctionStmt* function = environment.getFunction(expression.name);

    if (expression.arguments.size() != function->parameters.size()) {
        throw std::runtime_error(
            "Runtime error: function '" + expression.name + "' expected " +
            std::to_string(function->parameters.size()) + " arguments but received " +
            std::to_string(expression.arguments.size()) + ".");
    }

    Environment localEnvironment(&environment);

    try {
        for (std::size_t index = 0; index < function->parameters.size(); index++) {
            localEnvironment.variables[function->parameters[index]] =
                evaluate(*expression.arguments[index], environment);
        }

        executeBlock(function->body, localEnvironment);
        return std::string("");
    } catch (const ReturnSignal& signal) {
        return signal.value;
    }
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
        throw std::runtime_error("Runtime error: member access expects an object or agent.");
    }

    auto found = objectValue->find(expression.member);

    if (found == objectValue->end()) {
        throw std::runtime_error("Runtime error: object key '" + expression.member + "' not found.");
    }

    return found->second;
}

Value evaluateMethodCallExpression(const MethodCallExpr& expression, Environment& environment) {
    const auto* identifierExpr = dynamic_cast<const IdentifierExpr*>(expression.target.get());

    if (identifierExpr != nullptr && environment.hasAgent(identifierExpr->name)) {
        Environment::AgentDefinition& agent = environment.getAgentRef(identifierExpr->name);

        if (expression.method == "ask") {
            if (!environment.hasModule(kAiModuleName)) {
                throw std::runtime_error("Runtime error: module 'ai' must be imported before use.");
            }

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'ask' expected 1 argument.");
            }

            const std::string prompt = valueToString(evaluate(*expression.arguments[0], environment));
            const std::string response = requestAgent(agent, prompt);

            if (agent.memoryEnabled) {
                agent.history.push_back("User: " + prompt);
                agent.history.push_back("Agent: " + response);
            }

            return response;
        }

        if (expression.method == "remember") {
            if (expression.arguments.size() != 1) {
                throw std::runtime_error(
                    "Runtime error: agent method 'remember' expected 1 argument.");
            }

            agent.history.push_back(valueToString(evaluate(*expression.arguments[0], environment)));
            return static_cast<double>(agent.history.size());
        }

        if (expression.method == "clear") {
            if (!expression.arguments.empty()) {
                throw std::runtime_error("Runtime error: agent method 'clear' expected 0 arguments.");
            }

            agent.history.clear();
            return 0.0;
        }

        if (expression.method == "history") {
            if (!expression.arguments.empty()) {
                throw std::runtime_error(
                    "Runtime error: agent method 'history' expected 0 arguments.");
            }

            ArrayValue history;

            for (const auto& entry : agent.history) {
                history.push_back(entry);
            }

            return history;
        }

        if (expression.method == "tools") {
            if (!expression.arguments.empty()) {
                throw std::runtime_error("Runtime error: agent method 'tools' expected 0 arguments.");
            }

            ArrayValue tools;

            for (const auto& tool : agent.tools) {
                tools.push_back(tool.name);
            }

            return tools;
        }

        if (expression.method == "save") {
            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'save' expected 1 argument.");
            }

            const std::string path = valueToString(evaluate(*expression.arguments[0], environment));
            std::string content;

            for (std::size_t index = 0; index < agent.history.size(); index++) {
                if (index > 0) {
                    content += "\n";
                }

                content += agent.history[index];
            }

            return writeFileContents(path, content, false);
        }

        if (expression.method == "load") {
            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'load' expected 1 argument.");
            }

            const std::string path = valueToString(evaluate(*expression.arguments[0], environment));
            const std::vector<std::string> lines = splitLines(readFileContents(path));
            agent.history.insert(agent.history.end(), lines.begin(), lines.end());
            return static_cast<double>(agent.history.size());
        }

        if (expression.method == "http_get") {
            requireAgentTool(agent, "http");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'http_get' expected 1 argument.");
            }

            const std::string url = applyAgentHttpBaseUrl(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment)));
            const HttpResponse response = requestHttp("GET", url);
            return response.body;
        }

        if (expression.method == "http_request") {
            requireAgentTool(agent, "http");

            if (expression.arguments.size() != 3 && expression.arguments.size() != 4) {
                throw std::runtime_error(
                    "Runtime error: agent method 'http_request' expected 3 or 4 arguments.");
            }

            const std::string method = valueToString(evaluate(*expression.arguments[0], environment));
            const std::string url = applyAgentHttpBaseUrl(
                agent,
                valueToString(evaluate(*expression.arguments[1], environment)));
            const std::string body = valueToString(evaluate(*expression.arguments[2], environment));
            std::optional<ObjectValue> headers;

            if (expression.arguments.size() == 4) {
                Value headersValue = evaluate(*expression.arguments[3], environment);
                const auto* objectValue = std::get_if<ObjectValue>(&headersValue);

                if (objectValue == nullptr) {
                    throw std::runtime_error(
                        "Runtime error: agent method 'http_request' headers must be an object.");
                }

                headers = *objectValue;
            }

            const HttpResponse response =
                requestHttp(method, url, body, "application/json", headers);
            ObjectValue result;
            result["status"] = static_cast<double>(response.statusCode);
            result["body"] = response.body;
            return result;
        }

        if (expression.method == "exec") {
            requireAgentTool(agent, "process");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'exec' expected 1 argument.");
            }

            return executeCommandCapture(
                applyAgentProcessPrefix(
                    agent,
                    valueToString(evaluate(*expression.arguments[0], environment))));
        }

        if (expression.method == "run") {
            requireAgentTool(agent, "process");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'run' expected 1 argument.");
            }

            return executeCommandStatus(
                applyAgentProcessPrefix(
                    agent,
                    valueToString(evaluate(*expression.arguments[0], environment))));
        }

        if (expression.method == "read") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'read' expected 1 argument.");
            }

            return readFileContents(
                applyAgentFsRoot(
                    agent,
                    valueToString(evaluate(*expression.arguments[0], environment))));
        }

        if (expression.method == "write") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 2) {
                throw std::runtime_error("Runtime error: agent method 'write' expected 2 arguments.");
            }

            const std::string path = applyAgentFsRoot(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment)));
            const std::string content = valueToString(evaluate(*expression.arguments[1], environment));
            return writeFileContents(path, content, false);
        }

        if (expression.method == "append") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 2) {
                throw std::runtime_error("Runtime error: agent method 'append' expected 2 arguments.");
            }

            const std::string path = applyAgentFsRoot(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment)));
            const std::string content = valueToString(evaluate(*expression.arguments[1], environment));
            return writeFileContents(path, content, true);
        }

        if (expression.method == "list") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'list' expected 1 argument.");
            }

            const std::string rawPath = applyAgentFsRoot(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment)));
            const std::filesystem::path directory = resolvePath(rawPath);

            if (!std::filesystem::exists(directory)) {
                throw std::runtime_error("Runtime error: directory '" + rawPath + "' does not exist.");
            }

            if (!std::filesystem::is_directory(directory)) {
                throw std::runtime_error("Runtime error: path '" + rawPath + "' is not a directory.");
            }

            ArrayValue entries;

            for (const auto& entry : std::filesystem::directory_iterator(directory)) {
                entries.push_back(entry.path().filename().string());
            }

            return entries;
        }

        throw std::runtime_error("Runtime error: unsupported agent method '" + expression.method + "'.");
    }

    throw std::runtime_error("Runtime error: method calls are only supported for agents.");
}

Value evaluateIndexExpression(const IndexExpr& expression, Environment& environment) {
    Value target = evaluate(*expression.target, environment);
    Value index = evaluate(*expression.index, environment);

    if (const auto* arrayValue = std::get_if<ArrayValue>(&target)) {
        const int position = static_cast<int>(asNumber(index));

        if (position < 0 || position >= static_cast<int>(arrayValue->size())) {
            throw std::runtime_error("Runtime error: array index out of range.");
        }

        return (*arrayValue)[position];
    }

    if (const auto* objectValue = std::get_if<ObjectValue>(&target)) {
        const std::string key = asObjectKey(index);
        auto found = objectValue->find(key);

        if (found == objectValue->end()) {
            throw std::runtime_error("Runtime error: object key '" + key + "' not found.");
        }

        return found->second;
    }

    throw std::runtime_error("Runtime error: index target is not an array or object.");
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
                throw std::runtime_error("Runtime error: array index out of range.");
            }

            return (*arrayValue)[position];
        }

        if (auto* objectValue = std::get_if<ObjectValue>(&target)) {
            return (*objectValue)[asObjectKey(index)];
        }

        throw std::runtime_error("Runtime error: index target is not an array or object.");
    }

    throw std::runtime_error("Runtime error: invalid assignment target.");
}

Value evaluate(const Expr& expression, Environment& environment) {
    if (const auto* stringExpr = dynamic_cast<const StringExpr*>(&expression)) {
        return stringExpr->value;
    }

    if (const auto* numberExpr = dynamic_cast<const NumberExpr*>(&expression)) {
        return numberExpr->value;
    }

    if (const auto* identifierExpr = dynamic_cast<const IdentifierExpr*>(&expression)) {
        return environment.getVariable(identifierExpr->name);
    }

    if (const auto* binaryExpr = dynamic_cast<const BinaryExpr*>(&expression)) {
        return evaluateBinaryExpression(*binaryExpr, environment);
    }

    if (const auto* unaryExpr = dynamic_cast<const UnaryExpr*>(&expression)) {
        return evaluateUnaryExpression(*unaryExpr, environment);
    }

    if (const auto* arrayExpr = dynamic_cast<const ArrayExpr*>(&expression)) {
        return evaluateArrayExpression(*arrayExpr, environment);
    }

    if (const auto* objectExpr = dynamic_cast<const ObjectExpr*>(&expression)) {
        return evaluateObjectExpression(*objectExpr, environment);
    }

    if (const auto* indexExpr = dynamic_cast<const IndexExpr*>(&expression)) {
        return evaluateIndexExpression(*indexExpr, environment);
    }

    if (const auto* memberExpr = dynamic_cast<const MemberExpr*>(&expression)) {
        return evaluateMemberExpression(*memberExpr, environment);
    }

    if (const auto* callExpr = dynamic_cast<const CallExpr*>(&expression)) {
        return evaluateCallExpression(*callExpr, environment);
    }

    if (const auto* methodCallExpr = dynamic_cast<const MethodCallExpr*>(&expression)) {
        return evaluateMethodCallExpression(*methodCallExpr, environment);
    }

    if (const auto* aiExpr = dynamic_cast<const AIExpr*>(&expression)) {
        if (!environment.hasModule(kAiModuleName)) {
            throw std::runtime_error("Runtime error: module 'ai' must be imported before use.");
        }

        return requestOllama(valueToString(evaluate(*aiExpr->prompt, environment)));
    }

    throw std::runtime_error("Runtime error: unsupported expression.");
}

void execute(const Stmt& statement, Environment& environment) {
    if (const auto* importStmt = dynamic_cast<const ImportStmt*>(&statement)) {
        if (importStmt->module == "ai") {
            environment.modules.insert(importStmt->module);
            return;
        }

        const std::filesystem::path modulePath =
            currentExecutionDirectory() / (importStmt->module + ".syn");
        executeImportedModule(modulePath, environment);
        return;
    }

    if (const auto* assignmentStmt = dynamic_cast<const AssignmentStmt*>(&statement)) {
        environment.variables[assignmentStmt->name] =
            evaluate(*assignmentStmt->expression, environment);
        return;
    }

    if (const auto* indexAssignmentStmt = dynamic_cast<const IndexAssignmentStmt*>(&statement)) {
        resolveAssignmentTarget(*indexAssignmentStmt->target, environment) =
            evaluate(*indexAssignmentStmt->value, environment);
        return;
    }

    if (const auto* agentStmt = dynamic_cast<const AgentStmt*>(&statement)) {
        std::vector<Environment::AgentDefinition::ToolConfig> tools;

        for (const auto& tool : agentStmt->tools) {
            tools.push_back(Environment::AgentDefinition::ToolConfig{
                tool.name,
                tool.root,
                tool.prefix,
                tool.baseUrl,
            });
        }

        environment.agents[agentStmt->name] =
            Environment::AgentDefinition{
                agentStmt->role,
                agentStmt->memoryEnabled,
                agentStmt->model,
                agentStmt->temperature,
                agentStmt->goal,
                std::move(tools),
                {}};
        return;
    }

    if (const auto* functionStmt = dynamic_cast<const FunctionStmt*>(&statement)) {
        environment.functions[functionStmt->name] = functionStmt;
        return;
    }

    if (const auto* ifStmt = dynamic_cast<const IfStmt*>(&statement)) {
        if (isTruthy(evaluate(*ifStmt->condition, environment))) {
            executeBlock(ifStmt->thenBranch, environment);
        } else {
            executeBlock(ifStmt->elseBranch, environment);
        }
        return;
    }

    if (const auto* loopStmt = dynamic_cast<const LoopStmt*>(&statement)) {
        double iterations = asNumber(evaluate(*loopStmt->count, environment));

        if (iterations < 0) {
            throw std::runtime_error("Runtime error: loop count cannot be negative.");
        }

        for (int index = 0; index < static_cast<int>(iterations); index++) {
            try {
                executeBlock(loopStmt->body, environment);
            } catch (const ContinueSignal&) {
                continue;
            } catch (const BreakSignal&) {
                break;
            }
        }

        return;
    }

    if (const auto* whileStmt = dynamic_cast<const WhileStmt*>(&statement)) {
        while (isTruthy(evaluate(*whileStmt->condition, environment))) {
            try {
                executeBlock(whileStmt->body, environment);
            } catch (const ContinueSignal&) {
                continue;
            } catch (const BreakSignal&) {
                break;
            }
        }

        return;
    }

    if (const auto* forStmt = dynamic_cast<const ForStmt*>(&statement)) {
        Value iterable = evaluate(*forStmt->iterable, environment);
        const auto* arrayValue = std::get_if<ArrayValue>(&iterable);

        if (arrayValue == nullptr) {
            throw std::runtime_error("Runtime error: for expects an array.");
        }

        const bool hadPreviousValue = hasVariableInCurrentScope(environment, forStmt->iterator);
        Value previousValue = hadPreviousValue ? environment.variables[forStmt->iterator] : Value(0.0);

        try {
            for (const Value& item : *arrayValue) {
                environment.variables[forStmt->iterator] = item;
                try {
                    executeBlock(forStmt->body, environment);
                } catch (const ContinueSignal&) {
                    continue;
                } catch (const BreakSignal&) {
                    break;
                }
            }
        } catch (...) {
            if (hadPreviousValue) {
                environment.variables[forStmt->iterator] = previousValue;
            } else {
                environment.variables.erase(forStmt->iterator);
            }

            throw;
        }

        if (hadPreviousValue) {
            environment.variables[forStmt->iterator] = previousValue;
        } else {
            environment.variables.erase(forStmt->iterator);
        }

        return;
    }

    if (const auto* printStmt = dynamic_cast<const PrintStmt*>(&statement)) {
        std::cout << valueToString(evaluate(*printStmt->expression, environment)) << "\n";
        return;
    }

    if (const auto* returnStmt = dynamic_cast<const ReturnStmt*>(&statement)) {
        throw ReturnSignal{evaluate(*returnStmt->expression, environment)};
    }

    if (dynamic_cast<const BreakStmt*>(&statement) != nullptr) {
        throw BreakSignal{};
    }

    if (dynamic_cast<const ContinueStmt*>(&statement) != nullptr) {
        throw ContinueSignal{};
    }

    if (const auto* expressionStmt = dynamic_cast<const ExpressionStmt*>(&statement)) {
        evaluate(*expressionStmt->expression, environment);
        return;
    }

    throw std::runtime_error("Runtime error: unsupported statement.");
}

}  // namespace

void interpret(Program program) {
    Environment environment;
    loadedImports().clear();
    activeImports().clear();
    retainedPrograms().clear();
    retainedPrograms().push_back(std::make_shared<Program>(std::move(program)));

    try {
        executeProgram(*retainedPrograms().back(), environment);
    } catch (const BreakSignal&) {
        throw std::runtime_error("Runtime error: 'break' used outside a loop.");
    } catch (const ContinueSignal&) {
        throw std::runtime_error("Runtime error: 'continue' used outside a loop.");
    }
}

void interpretIncremental(Program program) {
    Environment& environment = incrementalEnvironment();
    retainedPrograms().push_back(std::make_shared<Program>(std::move(program)));

    try {
        executeProgram(*retainedPrograms().back(), environment);
    } catch (const BreakSignal&) {
        throw std::runtime_error("Runtime error: 'break' used outside a loop.");
    } catch (const ContinueSignal&) {
        throw std::runtime_error("Runtime error: 'continue' used outside a loop.");
    }
}

void resetInterpreter() {
    incrementalEnvironment() = Environment();
    loadedImports().clear();
    activeImports().clear();
    retainedPrograms().clear();
    cliArguments().clear();
    executionDirectoryStack().assign(1, std::filesystem::current_path());
}

void setExecutionDirectory(const std::string& directory) {
    executionDirectoryStack().assign(1, std::filesystem::path(directory));
}

void setCliArguments(const std::vector<std::string>& arguments) {
    cliArguments() = arguments;
}
