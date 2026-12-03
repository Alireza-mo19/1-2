// main.cpp - Git/GitHub simulator (phase 1)
#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>

namespace {

// Every user-facing error is thrown with this type and caught in the shell loop.
class CommandError : public std::runtime_error {
public:
    explicit CommandError(const std::string& message) : std::runtime_error(message) {}
};

// Splits a command line into tokens.
// Double quotes group a text with spaces into one token, and > / >> become tokens.
class CommandLine {
public:
    static std::vector<std::string> tokenize(const std::string& line) {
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

private:
    static void pushToken(std::vector<std::string>& tokens,
                          std::string& current,
                          bool& tokenStarted) {
        if (!tokenStarted) return;
        tokens.push_back(current);
        current.clear();
        tokenStarted = false;
    }
};

class Shell {
public:
    void run() {
        std::string line;
        bool running = true;

        while (running) {
            std::cout << "$ " << std::flush;
            if (!std::getline(std::cin, line)) break;   // end of input closes the program
            try {
                running = execute(line);
            } catch (const CommandError& error) {
                std::cout << "error: " << error.what() << std::endl;
            }
        }
    }

private:
    // Returns false when the shell must stop.
    bool execute(const std::string& line) {
        std::vector<std::string> tokens = CommandLine::tokenize(line);
        if (tokens.empty()) return true;

        const std::string& command = tokens[0];

        if (command == "exit") {
            if (tokens.size() > 1) throw CommandError("exit does not take any argument");
            return false;
        }

        throw CommandError("command not found: " + command);
    }
};

} // namespace

int main() {
    Shell shell;
    shell.run();
    return 0;
}