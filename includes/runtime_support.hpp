#ifndef SYN_RUNTIME_SUPPORT_HPP
#define SYN_RUNTIME_SUPPORT_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace runtime_support {

struct HttpResponse {
    int statusCode = 0;
    std::string body;
};

std::string trimString(const std::string& input);
std::string lowerString(std::string input);
std::string upperString(std::string input);

std::filesystem::path resolvePath(
    const std::filesystem::path& baseDirectory,
    const std::string& rawPath);

std::string readFileContents(
    const std::filesystem::path& baseDirectory,
    const std::string& rawPath);

double writeFileContents(
    const std::filesystem::path& baseDirectory,
    const std::string& rawPath,
    const std::string& content,
    bool append);

std::vector<std::string> splitLines(const std::string& content);

std::string executeCommandCapture(const std::string& command);
double executeCommandStatus(const std::string& command);

HttpResponse requestHttp(
    const std::string& method,
    const std::string& url,
    const std::optional<std::string>& body = std::nullopt,
    const std::optional<std::string>& contentType = std::nullopt,
    const std::vector<std::pair<std::string, std::string>>& headers = {});

std::string requestOllama(
    const std::string& prompt,
    const std::optional<std::string>& modelOverride = std::nullopt,
    const std::optional<double>& temperatureOverride = std::nullopt);

}  // namespace runtime_support

#endif
