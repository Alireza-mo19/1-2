#pragma once
#include <stdexcept>
#include <string>

class GitException : public std::runtime_error {
public:
    explicit GitException(const std::string& msg) : std::runtime_error(msg) {}
};