#pragma once
#include <art/core/Result.hpp>
#include <art/engine-runtime/HeadlessService.hpp>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
namespace art::mcp {
// JSON-RPC 2.0 messages over newline-delimited stdin/stdout.
class Server {
public:
    Server(engine_runtime::HeadlessService& runtime, std::vector<std::filesystem::path> allowed_roots);
    [[nodiscard]] Result<std::string> Handle(std::string_view request);
private:
    [[nodiscard]] bool AllowedPath(const std::filesystem::path& path) const;
    engine_runtime::HeadlessService& runtime_;
    std::vector<std::filesystem::path> allowed_roots_;
};
} // namespace art::mcp
