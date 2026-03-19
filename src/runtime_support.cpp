#include "runtime_support.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <vector>
#include <windows.h>
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")

namespace runtime_support {
namespace {

constexpr const char* kDefaultOllamaModel = "llama3.2";
constexpr wchar_t kOllamaHost[] = L"localhost";
constexpr INTERNET_PORT kOllamaPort = 11434;
constexpr wchar_t kOllamaPath[] = L"/api/generate";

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

std::wstring buildHttpHeaders(
    const std::optional<std::string>& contentType,
    const std::vector<std::pair<std::string, std::string>>& headersObject) {
    std::wstring headers;

    if (contentType.has_value()) {
        headers += L"Content-Type: " + wideFromUtf8(*contentType) + L"\r\n";
    }

    for (const auto& [name, value] : headersObject) {
        headers += wideFromUtf8(name) + L": " + wideFromUtf8(value) + L"\r\n";
    }

    return headers;
}

std::string readHttpResponse(HINTERNET request) {
    std::string response;
    DWORD available = 0;

    do {
        if (!WinHttpQueryDataAvailable(request, &available)) {
            throw std::runtime_error("Runtime error: failed to read HTTP response size.");
        }

        if (available == 0) {
            break;
        }

        std::vector<char> buffer(available);
        DWORD downloaded = 0;

        if (!WinHttpReadData(request, buffer.data(), available, &downloaded)) {
            throw std::runtime_error("Runtime error: failed to read HTTP response.");
        }

        response.append(buffer.data(), downloaded);
    } while (available > 0);

    return response;
}

}  // namespace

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

std::filesystem::path resolvePath(
    const std::filesystem::path& baseDirectory,
    const std::string& rawPath) {
    const std::filesystem::path path(rawPath);

    if (path.is_absolute()) {
        return path;
    }

    return baseDirectory / path;
}

std::string readFileContents(
    const std::filesystem::path& baseDirectory,
    const std::string& rawPath) {
    std::ifstream input(resolvePath(baseDirectory, rawPath), std::ios::binary);

    if (!input.is_open()) {
        throw std::runtime_error("Runtime error: could not open file '" + rawPath + "'.");
    }

    std::stringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

double writeFileContents(
    const std::filesystem::path& baseDirectory,
    const std::string& rawPath,
    const std::string& content,
    bool append) {
    std::ofstream output(
        resolvePath(baseDirectory, rawPath),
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

HttpResponse requestHttp(
    const std::string& method,
    const std::string& url,
    const std::optional<std::string>& body,
    const std::optional<std::string>& contentType,
    const std::vector<std::pair<std::string, std::string>>& headersObject) {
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
    const std::optional<std::string>& modelOverride,
    const std::optional<double>& temperatureOverride) {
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
    const HttpResponse response =
        requestHttp("POST", "http://localhost:11434/api/generate", body.str(), "application/json");

    if (response.statusCode != 200) {
        const std::optional<std::string> error = extractJsonStringField(response.body, "error");

        if (error.has_value()) {
            throw std::runtime_error("Runtime error: Ollama error: " + *error);
        }

        throw std::runtime_error(
            "Runtime error: Ollama request failed with status " +
            std::to_string(response.statusCode) + ".");
    }

    const std::optional<std::string> result = extractJsonStringField(response.body, "response");

    if (!result.has_value()) {
        throw std::runtime_error("Runtime error: invalid Ollama response.");
    }

    return *result;
}

}  // namespace runtime_support
