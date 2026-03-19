#include "interpreter.hpp"

#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <cctype>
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
#include <random>
#include <unordered_map>
#include <variant>
#include <vector>
#include <windows.h>
#include <winhttp.h>

#include "lexer.hpp"
#include "parser.hpp"

#pragma comment(lib, "winhttp.lib")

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
constexpr wchar_t kOllamaHost[] = L"localhost";
constexpr INTERNET_PORT kOllamaPort = 11434;
constexpr wchar_t kOllamaPath[] = L"/api/generate";

struct Environment {
    explicit Environment(Environment* parentEnvironment = nullptr)
        : parent(parentEnvironment) {}

    struct AgentDefinition {
        std::string role;
        bool memoryEnabled = false;
        std::string model;
        double temperature = 0.7;
        std::string goal;
        std::vector<std::string> tools;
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

struct HttpResponse {
    int statusCode = 0;
    std::string body;
};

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

std::string jsonEscape(const std::string& input) {
    std::string escaped;

    for (char ch : input) {
        switch (ch) {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }

    return escaped;
}

std::string jsonUnescape(std::string_view input) {
    std::string value;

    for (std::size_t index = 0; index < input.size(); index++) {
        char ch = input[index];

        if (ch != '\\') {
            value += ch;
            continue;
        }

        if (index + 1 >= input.size()) {
            break;
        }

        index++;

        switch (input[index]) {
            case '\\':
                value += '\\';
                break;
            case '"':
                value += '"';
                break;
            case 'n':
                value += '\n';
                break;
            case 'r':
                value += '\r';
                break;
            case 't':
                value += '\t';
                break;
            default:
                value += input[index];
                break;
        }
    }

    return value;
}

std::optional<std::string> extractJsonStringField(
    const std::string& json,
    const std::string& fieldName) {
    const std::string key = "\"" + fieldName + "\":\"";
    const std::size_t start = json.find(key);

    if (start == std::string::npos) {
        return std::nullopt;
    }

    std::size_t index = start + key.size();
    bool escaped = false;

    for (std::size_t end = index; end < json.size(); end++) {
        if (!escaped && json[end] == '"') {
            return jsonUnescape(std::string_view(json).substr(index, end - index));
        }

        escaped = (!escaped && json[end] == '\\');

        if (json[end] != '\\') {
            escaped = false;
        }
    }

    return std::nullopt;
}

std::string utf8FromWide(const std::wstring& input) {
    if (input.empty()) {
        return "";
    }

    const int size = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string output(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, input.c_str(), -1, output.data(), size, nullptr, nullptr);
    output.pop_back();
    return output;
}

std::wstring wideFromUtf8(const std::string& input) {
    if (input.empty()) {
        return L"";
    }

    const int size = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, nullptr, 0);
    std::wstring output(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, output.data(), size);
    output.pop_back();
    return output;
}

std::string readHttpResponse(HINTERNET request) {
    std::string response;
    DWORD available = 0;

    do {
        if (!WinHttpQueryDataAvailable(request, &available)) {
            throw std::runtime_error("Runtime error: failed to read Ollama response size.");
        }

        if (available == 0) {
            break;
        }

        std::vector<char> buffer(available);
        DWORD downloaded = 0;

        if (!WinHttpReadData(request, buffer.data(), available, &downloaded)) {
            throw std::runtime_error("Runtime error: failed to read Ollama response.");
        }

        response.append(buffer.data(), downloaded);
    } while (available > 0);

    return response;
}

std::wstring buildHttpHeaders(
    const std::optional<std::string>& contentType,
    const std::optional<ObjectValue>& headersObject);

HttpResponse requestHttp(
    const std::string& method,
    const std::string& url,
    const std::optional<std::string>& body = std::nullopt,
    const std::optional<std::string>& contentType = std::nullopt,
    const std::optional<ObjectValue>& headersObject = std::nullopt) {
    const std::wstring wideUrl = wideFromUtf8(url);

    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);
    components.dwSchemeLength = static_cast<DWORD>(-1);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);

    if (!WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &components)) {
        throw std::runtime_error("Runtime error: invalid URL '" + url + "'.");
    }

    const bool secure = components.nScheme == INTERNET_SCHEME_HTTPS;
    const std::wstring host(components.lpszHostName, components.dwHostNameLength);
    std::wstring path(components.lpszUrlPath, components.dwUrlPathLength);

    if (components.dwExtraInfoLength > 0) {
        path += std::wstring(components.lpszExtraInfo, components.dwExtraInfoLength);
    }

    HINTERNET session = WinHttpOpen(
        L"syn/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);

    if (session == nullptr) {
        throw std::runtime_error("Runtime error: failed to initialize WinHTTP.");
    }

    HINTERNET connection = WinHttpConnect(session, host.c_str(), components.nPort, 0);

    if (connection == nullptr) {
        WinHttpCloseHandle(session);
        throw std::runtime_error("Runtime error: could not connect to '" + url + "'.");
    }

    const std::wstring wideMethod = wideFromUtf8(method);
    HINTERNET request = WinHttpOpenRequest(
        connection,
        wideMethod.c_str(),
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        secure ? WINHTTP_FLAG_SECURE : 0);

    if (request == nullptr) {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        throw std::runtime_error("Runtime error: failed to create HTTP request.");
    }

    const std::wstring headers = buildHttpHeaders(contentType, headersObject);

    const std::string payload = body.value_or("");
    const BOOL sent = WinHttpSendRequest(
        request,
        headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
        headers.empty() ? 0 : static_cast<DWORD>(-1L),
        payload.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(payload.data()),
        static_cast<DWORD>(payload.size()),
        static_cast<DWORD>(payload.size()),
        0);

    if (!sent || !WinHttpReceiveResponse(request, nullptr)) {
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        throw std::runtime_error("Runtime error: HTTP request failed for '" + url + "'.");
    }

    DWORD statusCode = 0;
    DWORD statusCodeSize = sizeof(statusCode);
    WinHttpQueryHeaders(
        request,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusCodeSize,
        WINHTTP_NO_HEADER_INDEX);

    const std::string response = readHttpResponse(request);

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);

    return HttpResponse{static_cast<int>(statusCode), response};
}

std::string requestOllama(
    const std::string& prompt,
    const std::optional<std::string>& modelOverride = std::nullopt,
    const std::optional<double>& temperatureOverride = std::nullopt) {
    const char* envModel = std::getenv("SYN_OLLAMA_MODEL");
    const std::string model = modelOverride.has_value() && !modelOverride->empty()
        ? *modelOverride
        : (envModel != nullptr && envModel[0] != '\0') ? envModel : kDefaultOllamaModel;

    std::ostringstream body;
    body << "{\"model\":\"" << jsonEscape(model) << "\",\"prompt\":\"" << jsonEscape(prompt)
         << "\",\"stream\":false";

    if (temperatureOverride.has_value()) {
        body << ",\"options\":{\"temperature\":" << *temperatureOverride << "}";
    }

    body << "}";
    const std::string payload = body.str();

    HINTERNET session = WinHttpOpen(
        L"syn/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);

    if (session == nullptr) {
        throw std::runtime_error("Runtime error: failed to initialize WinHTTP.");
    }

    HINTERNET connection = WinHttpConnect(session, kOllamaHost, kOllamaPort, 0);

    if (connection == nullptr) {
        WinHttpCloseHandle(session);
        throw std::runtime_error("Runtime error: could not connect to Ollama.");
    }

    HINTERNET request = WinHttpOpenRequest(
        connection,
        L"POST",
        kOllamaPath,
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        0);

    if (request == nullptr) {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        throw std::runtime_error("Runtime error: failed to create Ollama request.");
    }

    const wchar_t* headers = L"Content-Type: application/json\r\n";
    const BOOL sent = WinHttpSendRequest(
        request,
        headers,
        static_cast<DWORD>(-1L),
        const_cast<char*>(payload.data()),
        static_cast<DWORD>(payload.size()),
        static_cast<DWORD>(payload.size()),
        0);

    if (!sent || !WinHttpReceiveResponse(request, nullptr)) {
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        throw std::runtime_error(
            "Runtime error: failed to call Ollama. Is Ollama running on http://localhost:11434?");
    }

    DWORD statusCode = 0;
    DWORD statusCodeSize = sizeof(statusCode);
    WinHttpQueryHeaders(
        request,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusCodeSize,
        WINHTTP_NO_HEADER_INDEX);

    const std::string response = readHttpResponse(request);

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);

    if (statusCode != 200) {
        const std::optional<std::string> error = extractJsonStringField(response, "error");

        if (error.has_value()) {
            throw std::runtime_error("Runtime error: Ollama error: " + *error);
        }

        throw std::runtime_error(
            "Runtime error: Ollama request failed with status " + std::to_string(statusCode) + ".");
    }

    const std::optional<std::string> result = extractJsonStringField(response, "response");

    if (!result.has_value()) {
        throw std::runtime_error("Runtime error: invalid Ollama response.");
    }

    return *result;
}

std::string requestAgent(const Environment::AgentDefinition& agent, const std::string& prompt) {
    std::string composedPrompt = "You are acting as: " + agent.role;

    if (!agent.goal.empty()) {
        composedPrompt += "\nGoal: " + agent.goal;
    }

    if (!agent.tools.empty()) {
        composedPrompt += "\nEnabled tools:";

        for (const std::string& tool : agent.tools) {
            composedPrompt += "\n- " + tool;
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

    throw std::runtime_error("Runtime error: expected a number.");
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
    std::size_t start = 0;

    while (start < input.size() &&
           std::isspace(static_cast<unsigned char>(input[start]))) {
        start++;
    }

    std::size_t end = input.size();

    while (end > start &&
           std::isspace(static_cast<unsigned char>(input[end - 1]))) {
        end--;
    }

    return input.substr(start, end - start);
}

std::string lowerString(std::string input) {
    for (char& ch : input) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }

    return input;
}

std::string upperString(std::string input) {
    for (char& ch : input) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }

    return input;
}

std::wstring buildHttpHeaders(
    const std::optional<std::string>& contentType,
    const std::optional<ObjectValue>& headersObject) {
    std::wstring headers;

    if (contentType.has_value()) {
        headers += L"Content-Type: " + wideFromUtf8(*contentType) + L"\r\n";
    }

    if (headersObject.has_value()) {
        for (const auto& [name, value] : *headersObject) {
            headers += wideFromUtf8(name) + L": " + wideFromUtf8(valueToString(value)) + L"\r\n";
        }
    }

    return headers;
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
    const std::filesystem::path path(rawPath);

    if (path.is_absolute()) {
        return path;
    }

    return currentExecutionDirectory() / path;
}

std::string readFileContents(const std::string& rawPath) {
    std::ifstream input(resolvePath(rawPath), std::ios::binary);

    if (!input.is_open()) {
        throw std::runtime_error("Runtime error: could not open file '" + rawPath + "'.");
    }

    std::stringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

double writeFileContents(const std::string& rawPath, const std::string& content, bool append) {
    std::ofstream output(
        resolvePath(rawPath),
        std::ios::binary | (append ? std::ios::app : std::ios::trunc));

    if (!output.is_open()) {
        throw std::runtime_error(
            std::string("Runtime error: could not ") + (append ? "append file '" : "write file '") +
            rawPath + "'.");
    }

    output << content;
    return static_cast<double>(content.size());
}

std::vector<std::string> splitLines(const std::string& content) {
    std::vector<std::string> lines;
    std::stringstream stream(content);
    std::string line;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (!line.empty()) {
            lines.push_back(line);
        }
    }

    return lines;
}

bool agentHasTool(const Environment::AgentDefinition& agent, const std::string& toolName) {
    return std::find(agent.tools.begin(), agent.tools.end(), toolName) != agent.tools.end();
}

void requireAgentTool(const Environment::AgentDefinition& agent, const std::string& toolName) {
    if (!agentHasTool(agent, toolName)) {
        throw std::runtime_error(
            "Runtime error: agent does not have tool '" + toolName + "' enabled.");
    }
}

std::string executeCommandCapture(const std::string& command) {
    FILE* pipe = _popen(command.c_str(), "r");

    if (pipe == nullptr) {
        throw std::runtime_error("Runtime error: failed to execute command.");
    }

    std::string output;
    char buffer[256];

    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
    }

    const int exitCode = _pclose(pipe);

    if (exitCode != 0) {
        throw std::runtime_error(
            "Runtime error: command failed with exit code " + std::to_string(exitCode) + ".");
    }

    return output;
}

double executeCommandStatus(const std::string& command) {
    return static_cast<double>(std::system(command.c_str()));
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

    if (expression.op == "==") {
        return valuesEqual(left, right) ? 1.0 : 0.0;
    }

    if (expression.op == "!=") {
        return valuesEqual(left, right) ? 0.0 : 1.0;
    }

    if (expression.op == "<") {
        return asNumber(left) < asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == "<=") {
        return asNumber(left) <= asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == ">") {
        return asNumber(left) > asNumber(right) ? 1.0 : 0.0;
    }

    if (expression.op == ">=") {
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
                    tools.push_back(tool);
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
                tools.push_back(tool);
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

            const std::string url = valueToString(evaluate(*expression.arguments[0], environment));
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
            const std::string url = valueToString(evaluate(*expression.arguments[1], environment));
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
                valueToString(evaluate(*expression.arguments[0], environment)));
        }

        if (expression.method == "run") {
            requireAgentTool(agent, "process");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'run' expected 1 argument.");
            }

            return executeCommandStatus(
                valueToString(evaluate(*expression.arguments[0], environment)));
        }

        if (expression.method == "read") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'read' expected 1 argument.");
            }

            return readFileContents(valueToString(evaluate(*expression.arguments[0], environment)));
        }

        if (expression.method == "write") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 2) {
                throw std::runtime_error("Runtime error: agent method 'write' expected 2 arguments.");
            }

            const std::string path = valueToString(evaluate(*expression.arguments[0], environment));
            const std::string content = valueToString(evaluate(*expression.arguments[1], environment));
            return writeFileContents(path, content, false);
        }

        if (expression.method == "append") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 2) {
                throw std::runtime_error("Runtime error: agent method 'append' expected 2 arguments.");
            }

            const std::string path = valueToString(evaluate(*expression.arguments[0], environment));
            const std::string content = valueToString(evaluate(*expression.arguments[1], environment));
            return writeFileContents(path, content, true);
        }

        if (expression.method == "list") {
            requireAgentTool(agent, "fs");

            if (expression.arguments.size() != 1) {
                throw std::runtime_error("Runtime error: agent method 'list' expected 1 argument.");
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
        environment.agents[agentStmt->name] =
            Environment::AgentDefinition{
                agentStmt->role,
                agentStmt->memoryEnabled,
                agentStmt->model,
                agentStmt->temperature,
                agentStmt->goal,
                agentStmt->tools,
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
