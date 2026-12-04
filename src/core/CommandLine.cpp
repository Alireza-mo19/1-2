#include "CommandLine.h"

#include "CommandError.h"

std::vector<std::string> CommandLine::tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;
    bool tokenStarted = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (inQuotes) {
            if (c == '"') inQuotes = false;
            else current += c;
            continue;
        }

        if (c == '"') {
            inQuotes = true;
            tokenStarted = true;
        } else if (c == ' ' || c == '\t') {
            pushToken(tokens, current, tokenStarted);
        } else if (c == '>') {
            pushToken(tokens, current, tokenStarted);
            if (i + 1 < line.size() && line[i + 1] == '>') {
                tokens.push_back(">>");
                ++i;
            } else {
                tokens.push_back(">");
            }
        } else {
            current += c;
            tokenStarted = true;
        }
    }

    if (inQuotes) throw CommandError("syntax error: unterminated double quote");
    pushToken(tokens, current, tokenStarted);
    return tokens;
}

void CommandLine::pushToken(std::vector<std::string>& tokens,
                            std::string& current,
                            bool& tokenStarted) {
    if (!tokenStarted) return;
    tokens.push_back(current);
    current.clear();
    tokenStarted = false;
}
