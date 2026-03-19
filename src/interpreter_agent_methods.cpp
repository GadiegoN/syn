#include "interpreter_internal.hpp"

#include <filesystem>

namespace syn::interpreter_internal {

std::optional<Value> tryEvaluateAgentMethodCall(
    const MethodCallExpr& expression,
    Environment::AgentDefinition& agent,
    Environment& environment) {
    if (expression.method == "ask") {
        if (!environment.hasModule("ai")) {
            throwRuntimeError("Runtime error: module 'ai' must be imported before use.", &expression.location);
        }

        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: agent method 'ask' expected 1 argument.", &expression.location);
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
            throwRuntimeError("Runtime error: agent method 'remember' expected 1 argument.", &expression.location);
        }

        agent.history.push_back(valueToString(evaluate(*expression.arguments[0], environment)));
        return static_cast<double>(agent.history.size());
    }

    if (expression.method == "clear") {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: agent method 'clear' expected 0 arguments.", &expression.location);
        }

        agent.history.clear();
        return 0.0;
    }

    if (expression.method == "history") {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: agent method 'history' expected 0 arguments.", &expression.location);
        }

        ArrayValue history;
        for (const auto& entry : agent.history) {
            history.push_back(entry);
        }
        return history;
    }

    if (expression.method == "tools") {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: agent method 'tools' expected 0 arguments.", &expression.location);
        }

        ArrayValue tools;
        for (const auto& tool : agent.tools) {
            tools.push_back(tool.name);
        }
        return tools;
    }

    if (expression.method == "save") {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: agent method 'save' expected 1 argument.", &expression.location);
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
            throwRuntimeError("Runtime error: agent method 'load' expected 1 argument.", &expression.location);
        }

        const std::string path = valueToString(evaluate(*expression.arguments[0], environment));
        const std::vector<std::string> lines = splitLines(readFileContents(path));
        agent.history.insert(agent.history.end(), lines.begin(), lines.end());
        return static_cast<double>(agent.history.size());
    }

    if (expression.method == "http_get") {
        requireAgentTool(agent, "http");

        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: agent method 'http_get' expected 1 argument.", &expression.location);
        }

        const std::string url = applyAgentHttpBaseUrl(
            agent,
            valueToString(evaluate(*expression.arguments[0], environment)));
        return requestHttp("GET", url).body;
    }

    if (expression.method == "http_request") {
        requireAgentTool(agent, "http");

        if (expression.arguments.size() != 3 && expression.arguments.size() != 4) {
            throwRuntimeError(
                "Runtime error: agent method 'http_request' expected 3 or 4 arguments.",
                &expression.location);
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
                throwRuntimeError(
                    "Runtime error: agent method 'http_request' headers must be an object.",
                    &expression.location);
            }

            headers = *objectValue;
        }

        const HttpResponse response = requestHttp(method, url, body, "application/json", headers);
        ObjectValue result;
        result["status"] = static_cast<double>(response.statusCode);
        result["body"] = response.body;
        return result;
    }

    if (expression.method == "exec") {
        requireAgentTool(agent, "process");

        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: agent method 'exec' expected 1 argument.", &expression.location);
        }

        return executeCommandCapture(
            applyAgentProcessPrefix(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment))));
    }

    if (expression.method == "run") {
        requireAgentTool(agent, "process");

        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: agent method 'run' expected 1 argument.", &expression.location);
        }

        return executeCommandStatus(
            applyAgentProcessPrefix(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment))));
    }

    if (expression.method == "read") {
        requireAgentTool(agent, "fs");

        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: agent method 'read' expected 1 argument.", &expression.location);
        }

        return readFileContents(
            applyAgentFsRoot(
                agent,
                valueToString(evaluate(*expression.arguments[0], environment))));
    }

    if (expression.method == "write") {
        requireAgentTool(agent, "fs");

        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: agent method 'write' expected 2 arguments.", &expression.location);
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
            throwRuntimeError("Runtime error: agent method 'append' expected 2 arguments.", &expression.location);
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
            throwRuntimeError("Runtime error: agent method 'list' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = applyAgentFsRoot(
            agent,
            valueToString(evaluate(*expression.arguments[0], environment)));
        const std::filesystem::path directory = resolvePath(rawPath);

        if (!std::filesystem::exists(directory)) {
            throwRuntimeError("Runtime error: directory '" + rawPath + "' does not exist.", &expression.location);
        }

        if (!std::filesystem::is_directory(directory)) {
            throwRuntimeError("Runtime error: path '" + rawPath + "' is not a directory.", &expression.location);
        }

        ArrayValue entries;
        for (const auto& entry : std::filesystem::directory_iterator(directory)) {
            entries.push_back(entry.path().filename().string());
        }

        return entries;
    }

    return std::nullopt;
}

}  // namespace syn::interpreter_internal
