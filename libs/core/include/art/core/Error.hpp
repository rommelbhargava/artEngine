#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace art {
enum class ErrorCode : std::uint32_t {
    InvalidArgument = 1,
    Unsupported = 2,
    OutOfMemory = 3,
    NotFound = 4,
    DeviceLost = 5,
    ImportFailed = 6,
    DependencyFailed = 7,
    Cancelled = 8,
    PermissionDenied = 9
};

struct ErrorContext {
    std::string key;
    std::string value;
};

struct Error {
    ErrorCode code;
    std::string message;
    std::vector<ErrorContext> context;

    explicit Error(ErrorCode category, std::string description = {},
                   std::vector<ErrorContext> identifiers = {})
        : code(category), message(std::move(description)),
          context(std::move(identifiers)) {}
};
} // namespace art
