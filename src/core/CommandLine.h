#pragma once

#include <string>
#include <vector>

// Splits a command line into tokens.
// Double quotes group a text with spaces into one token, and > / >> become tokens.
class CommandLine {
public:
    static std::vector<std::string> tokenize(const std::string& line);

private:
    static void pushToken(std::vector<std::string>& tokens,
                          std::string& current,
                          bool& tokenStarted);
};
