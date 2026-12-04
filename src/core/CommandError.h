#pragma once

#include <stdexcept>
#include <string>

// Every user-facing error is thrown with this type and caught in the shell loop.
class CommandError : public std::runtime_error {
public:
    explicit CommandError(const std::string& message) : std::runtime_error(message) {}
};
