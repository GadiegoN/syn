#include "interpreter_internal.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <random>
#include <thread>

namespace syn::interpreter_internal {
namespace {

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

std::optional<Value> tryEvaluateCollectionBuiltin(const CallExpr& expression, Environment& environment) {
    if (expression.name == kLenFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'len' expected 1 argument.", &expression.location);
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

        throwRuntimeError("Runtime error: len expects a string, array, or object.", &expression.location);
    }

    if (expression.name == kPushFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'push' expected 2 arguments.", &expression.location);
        }

        Value& target = resolveAssignmentTarget(*expression.arguments[0], environment);
        auto* arrayValue = std::get_if<ArrayValue>(&target);

        if (arrayValue == nullptr) {
            throwRuntimeError("Runtime error: push expects an array target.", &expression.location);
        }

        arrayValue->push_back(evaluate(*expression.arguments[1], environment));
        return static_cast<double>(arrayValue->size());
    }

    if (expression.name == kPopFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'pop' expected 1 argument.", &expression.location);
        }

        Value& target = resolveAssignmentTarget(*expression.arguments[0], environment);
        auto* arrayValue = std::get_if<ArrayValue>(&target);

        if (arrayValue == nullptr) {
            throwRuntimeError("Runtime error: pop expects an array target.", &expression.location);
        }

        if (arrayValue->empty()) {
            throwRuntimeError("Runtime error: pop cannot be used on an empty array.", &expression.location);
        }

        Value value = arrayValue->back();
        arrayValue->pop_back();
        return value;
    }

    if (expression.name == kKeysFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'keys' expected 1 argument.", &expression.location);
        }

        Value value = evaluate(*expression.arguments[0], environment);
        const auto* objectValue = std::get_if<ObjectValue>(&value);

        if (objectValue == nullptr) {
            throwRuntimeError("Runtime error: keys expects an object.", &expression.location);
        }

        ArrayValue keys;
        for (const auto& [key, _] : *objectValue) {
            keys.push_back(key);
        }

        return keys;
    }

    if (expression.name == kValuesFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'values' expected 1 argument.", &expression.location);
        }

        Value value = evaluate(*expression.arguments[0], environment);
        const auto* objectValue = std::get_if<ObjectValue>(&value);

        if (objectValue == nullptr) {
            throwRuntimeError("Runtime error: values expects an object.", &expression.location);
        }

        ArrayValue values;
        for (const auto& [_, fieldValue] : *objectValue) {
            values.push_back(fieldValue);
        }

        return values;
    }

    return std::nullopt;
}

std::optional<Value> tryEvaluateStringBuiltin(const CallExpr& expression, Environment& environment) {
    if (expression.name == kStrFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'str' expected 1 argument.", &expression.location);
        }

        return valueToString(evaluate(*expression.arguments[0], environment));
    }

    if (expression.name == kNumFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'num' expected 1 argument.", &expression.location);
        }

        Value value = evaluate(*expression.arguments[0], environment);

        if (const auto* numberValue = std::get_if<double>(&value)) {
            return *numberValue;
        }

        if (const auto* stringValue = std::get_if<std::string>(&value)) {
            char* end = nullptr;
            const double result = std::strtod(stringValue->c_str(), &end);

            if (end == stringValue->c_str() || (end != nullptr && *end != '\0')) {
                throwRuntimeError(
                    "Runtime error: num could not parse '" + *stringValue + "'.",
                    &expression.location);
            }

            return result;
        }

        throwRuntimeError("Runtime error: num expects a string or number.", &expression.location);
    }

    if (expression.name == kContainsFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'contains' expected 2 arguments.", &expression.location);
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string fragment = valueToString(evaluate(*expression.arguments[1], environment));
        return text.find(fragment) != std::string::npos ? 1.0 : 0.0;
    }

    if (expression.name == kStartsWithFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'starts_with' expected 2 arguments.", &expression.location);
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string prefix = valueToString(evaluate(*expression.arguments[1], environment));
        return text.rfind(prefix, 0) == 0 ? 1.0 : 0.0;
    }

    if (expression.name == kEndsWithFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'ends_with' expected 2 arguments.", &expression.location);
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
            throwRuntimeError("Runtime error: function 'split' expected 2 arguments.", &expression.location);
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string separator = valueToString(evaluate(*expression.arguments[1], environment));

        if (separator.empty()) {
            throwRuntimeError("Runtime error: split separator cannot be empty.", &expression.location);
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
            throwRuntimeError("Runtime error: function 'join' expected 2 arguments.", &expression.location);
        }

        Value value = evaluate(*expression.arguments[0], environment);
        const auto* arrayValue = std::get_if<ArrayValue>(&value);

        if (arrayValue == nullptr) {
            throwRuntimeError("Runtime error: join expects an array as first argument.", &expression.location);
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
            throwRuntimeError("Runtime error: function 'replace' expected 3 arguments.", &expression.location);
        }

        const std::string text = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string search = valueToString(evaluate(*expression.arguments[1], environment));
        const std::string replacement = valueToString(evaluate(*expression.arguments[2], environment));

        if (search.empty()) {
            throwRuntimeError("Runtime error: replace search cannot be empty.", &expression.location);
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
            throwRuntimeError("Runtime error: function 'trim' expected 1 argument.", &expression.location);
        }

        return trimString(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    if (expression.name == kLowerFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'lower' expected 1 argument.", &expression.location);
        }

        return lowerString(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    if (expression.name == kUpperFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'upper' expected 1 argument.", &expression.location);
        }

        return upperString(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    return std::nullopt;
}

std::optional<Value> tryEvaluateFilesystemBuiltin(const CallExpr& expression, Environment& environment) {
    if (expression.name == kReadFileFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'read_file' expected 1 argument.", &expression.location);
        }

        return readFileContents(valueToString(evaluate(*expression.arguments[0], environment)));
    }

    if (expression.name == kWriteFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'write_file' expected 2 arguments.", &expression.location);
        }

        return writeFileContents(
            valueToString(evaluate(*expression.arguments[0], environment)),
            valueToString(evaluate(*expression.arguments[1], environment)),
            false);
    }

    if (expression.name == kAppendFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'append_file' expected 2 arguments.", &expression.location);
        }

        return writeFileContents(
            valueToString(evaluate(*expression.arguments[0], environment)),
            valueToString(evaluate(*expression.arguments[1], environment)),
            true);
    }

    if (expression.name == kExistsFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'exists' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::exists(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kDeleteFileFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'delete_file' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::remove(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kListDirFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'list_dir' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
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

    if (expression.name == kMkdirFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'mkdir' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::create_directories(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kIsFileFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'is_file' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::is_regular_file(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kIsDirFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'is_dir' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::is_directory(resolvePath(rawPath)) ? 1.0 : 0.0;
    }

    if (expression.name == kCopyFileFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'copy_file' expected 2 arguments.", &expression.location);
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
            throwRuntimeError("Runtime error: function 'move_file' expected 2 arguments.", &expression.location);
        }

        const std::string from = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string to = valueToString(evaluate(*expression.arguments[1], environment));
        std::filesystem::rename(resolvePath(from), resolvePath(to));
        return 1.0;
    }

    if (expression.name == kPathJoinFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'path_join' expected 2 arguments.", &expression.location);
        }

        const std::string left = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string right = valueToString(evaluate(*expression.arguments[1], environment));
        return (std::filesystem::path(left) / right).string();
    }

    if (expression.name == kFilenameFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'filename' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::path(rawPath).filename().string();
    }

    if (expression.name == kParentDirFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'parent_dir' expected 1 argument.", &expression.location);
        }

        const std::string rawPath = valueToString(evaluate(*expression.arguments[0], environment));
        return std::filesystem::path(rawPath).parent_path().string();
    }

    return std::nullopt;
}

std::optional<Value> tryEvaluateRuntimeBuiltin(const CallExpr& expression, Environment& environment) {
    if (expression.name == kEnvFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'env' expected 1 argument.", &expression.location);
        }

        const std::string name = valueToString(evaluate(*expression.arguments[0], environment));
        const char* value = std::getenv(name.c_str());
        return value != nullptr ? std::string(value) : std::string("");
    }

    if (expression.name == kCwdFunctionName) {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: function 'cwd' expected 0 arguments.", &expression.location);
        }

        return currentExecutionDirectory().string();
    }

    if (expression.name == kArgsFunctionName) {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: function 'args' expected 0 arguments.", &expression.location);
        }

        ArrayValue values;
        for (const std::string& argument : cliArguments()) {
            values.push_back(argument);
        }

        return values;
    }

    if (expression.name == kTimeFunctionName) {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: function 'time' expected 0 arguments.", &expression.location);
        }

        const auto now = std::chrono::system_clock::now();
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch());
        return static_cast<double>(seconds.count());
    }

    if (expression.name == kSleepFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'sleep' expected 1 argument.", &expression.location);
        }

        const double milliseconds = asNumber(evaluate(*expression.arguments[0], environment));

        if (milliseconds < 0) {
            throwRuntimeError("Runtime error: sleep duration cannot be negative.", &expression.location);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(milliseconds)));
        return 0.0;
    }

    if (expression.name == kRandFunctionName) {
        if (!expression.arguments.empty()) {
            throwRuntimeError("Runtime error: function 'rand' expected 0 arguments.", &expression.location);
        }

        std::uniform_real_distribution<double> distribution(0.0, 1.0);
        return distribution(randomEngine());
    }

    if (expression.name == kRandIntFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'rand_int' expected 2 arguments.", &expression.location);
        }

        const int minimum = static_cast<int>(asNumber(evaluate(*expression.arguments[0], environment)));
        const int maximum = static_cast<int>(asNumber(evaluate(*expression.arguments[1], environment)));

        if (minimum > maximum) {
            throwRuntimeError("Runtime error: rand_int expected min <= max.", &expression.location);
        }

        std::uniform_int_distribution<int> distribution(minimum, maximum);
        return static_cast<double>(distribution(randomEngine()));
    }

    if (expression.name == kInputFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'input' expected 1 argument.", &expression.location);
        }

        const std::string prompt = valueToString(evaluate(*expression.arguments[0], environment));
        std::cout << prompt;
        std::string line;
        std::getline(std::cin, line);
        return line;
    }

    return std::nullopt;
}

std::optional<Value> tryEvaluateHttpBuiltin(const CallExpr& expression, Environment& environment) {
    if (expression.name == kHttpGetFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'http_get' expected 1 argument.", &expression.location);
        }

        const std::string url = valueToString(evaluate(*expression.arguments[0], environment));
        const HttpResponse response = requestHttp("GET", url);

        if (response.statusCode < 200 || response.statusCode >= 300) {
            throwRuntimeError(
                "Runtime error: HTTP GET failed with status " + std::to_string(response.statusCode) + ".",
                &expression.location);
        }

        return response.body;
    }

    if (expression.name == kHttpPostFunctionName) {
        if (expression.arguments.size() != 2) {
            throwRuntimeError("Runtime error: function 'http_post' expected 2 arguments.", &expression.location);
        }

        const std::string url = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string body = valueToString(evaluate(*expression.arguments[1], environment));
        const HttpResponse response = requestHttp("POST", url, body, "application/json");

        if (response.statusCode < 200 || response.statusCode >= 300) {
            throwRuntimeError(
                "Runtime error: HTTP POST failed with status " + std::to_string(response.statusCode) + ".",
                &expression.location);
        }

        return response.body;
    }

    if (expression.name == kHttpRequestFunctionName) {
        if (expression.arguments.size() != 3 && expression.arguments.size() != 4) {
            throwRuntimeError(
                "Runtime error: function 'http_request' expected 3 or 4 arguments.",
                &expression.location);
        }

        const std::string method = valueToString(evaluate(*expression.arguments[0], environment));
        const std::string url = valueToString(evaluate(*expression.arguments[1], environment));
        const std::string body = valueToString(evaluate(*expression.arguments[2], environment));
        std::optional<ObjectValue> headers;

        if (expression.arguments.size() == 4) {
            Value headersValue = evaluate(*expression.arguments[3], environment);
            const auto* objectValue = std::get_if<ObjectValue>(&headersValue);

            if (objectValue == nullptr) {
                throwRuntimeError("Runtime error: http_request headers must be an object.", &expression.location);
            }

            headers = *objectValue;
        }

        const HttpResponse response = requestHttp(method, url, body, "application/json", headers);
        ObjectValue result;
        result["status"] = static_cast<double>(response.statusCode);
        result["body"] = response.body;
        return result;
    }

    return std::nullopt;
}

std::optional<Value> tryEvaluateProcessBuiltin(const CallExpr& expression, Environment& environment) {
    if (expression.name == kExecFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'exec' expected 1 argument.", &expression.location);
        }

        const std::string command = valueToString(evaluate(*expression.arguments[0], environment));
        return executeCommandCapture(command);
    }

    if (expression.name == kRunFunctionName) {
        if (expression.arguments.size() != 1) {
            throwRuntimeError("Runtime error: function 'run' expected 1 argument.", &expression.location);
        }

        const std::string command = valueToString(evaluate(*expression.arguments[0], environment));
        return executeCommandStatus(command);
    }

    return std::nullopt;
}

}  // namespace

std::optional<Value> tryEvaluateBuiltinCall(const CallExpr& expression, Environment& environment) {
    if (auto result = tryEvaluateCollectionBuiltin(expression, environment); result.has_value()) {
        return result;
    }

    if (auto result = tryEvaluateStringBuiltin(expression, environment); result.has_value()) {
        return result;
    }

    if (auto result = tryEvaluateFilesystemBuiltin(expression, environment); result.has_value()) {
        return result;
    }

    if (auto result = tryEvaluateRuntimeBuiltin(expression, environment); result.has_value()) {
        return result;
    }

    if (auto result = tryEvaluateHttpBuiltin(expression, environment); result.has_value()) {
        return result;
    }

    if (auto result = tryEvaluateProcessBuiltin(expression, environment); result.has_value()) {
        return result;
    }

    return std::nullopt;
}

}  // namespace syn::interpreter_internal
