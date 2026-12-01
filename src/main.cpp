#include <iostream>
#include <string>
#include <vector>
#include <sstream>

#include "core/Repository.h"

static std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);
    return tokens;
}

int main() {
    Repository repo;
    std::string line;

    while (true) {
        std::cout << "$ ";
        if (!std::getline(std::cin, line)) break;
        if (line == "exit") break;
        if (line.empty()) continue;

        try {
            auto t = tokenize(line);
            if (t.empty()) continue;

            if (t[0] == "git" && t.size() >= 2 && t[1] == "config") {
                if (t.size() < 4) throw GitException("usage: git config user.name|user.email <value>");
                std::string value;
                for (size_t i = 3; i < t.size(); ++i) {
                    if (i > 3) value += " ";
                    value += t[i];
                }
                if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                    value = value.substr(1, value.size() - 2);
                if (t[2] == "user.name")  repo.userName = value;
                else if (t[2] == "user.email") repo.userEmail = value;
                else throw GitException("unknown config key: " + t[2]);
            }
            else if (t[0] == "git" && t.size() == 2 && t[1] == "init") {
                repo.init();
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "branch") {
                if (t.size() == 2) repo.listBranches();
                else if (t.size() == 3 && t[2] != "-d") repo.createBranch(t[2]);
                else if (t.size() == 4 && t[2] == "-d") repo.deleteBranch(t[3]);
                else throw GitException("usage: git branch [-d <name>] | <name>");
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "add") {
                if (t.size() < 3) throw GitException("usage: git add <file> [--content \"...|...\"]");
                std::string path = t[2];
                std::vector<std::string> content;
                if (t.size() >= 5 && t[3] == "--content") {
                    std::string joined;
                    for (size_t i = 4; i < t.size(); ++i) {
                        if (i > 4) joined += " ";
                        joined += t[i];
                    }
                    if (joined.size() >= 2 && joined.front() == '"' && joined.back() == '"')
                        joined = joined.substr(1, joined.size() - 2);
                    std::stringstream ss(joined);
                    std::string seg;
                    while (std::getline(ss, seg, '|')) content.push_back(seg);
                }
                repo.addFile(path, content);
            }
            else if (t[0] == "write" && t.size() >= 4 && t[2] == "--content") {
                std::string path = t[1];
                std::string joined;
                for (size_t i = 3; i < t.size(); ++i) {
                    if (i > 3) joined += " ";
                    joined += t[i];
                }
                if (joined.size() >= 2 && joined.front() == '"' && joined.back() == '"')
                    joined = joined.substr(1, joined.size() - 2);
                std::vector<std::string> content;
                std::stringstream ss(joined);
                std::string seg;
                while (std::getline(ss, seg, '|')) content.push_back(seg);
                repo.writeFile(path, content);
            }
            else if (t[0] == "rm" && t.size() == 2) {
                repo.rmFile(t[1]);
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "commit") {
                if (t.size() < 4 || t[2] != "-m") throw GitException("usage: git commit -m \"<message>\"");
                std::string msg;
                for (size_t i = 3; i < t.size(); ++i) {
                    if (i > 3) msg += " ";
                    msg += t[i];
                }
                if (msg.size() >= 2 && msg.front() == '"' && msg.back() == '"')
                    msg = msg.substr(1, msg.size() - 2);
                repo.commit(msg);
            }
            else if (t[0] == "git" && t.size() == 2 && t[1] == "log") {
                repo.log();
            }
            else if (t[0] == "git" && t.size() == 2 && t[1] == "status") {
                repo.status();
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "checkout") {
                if (t.size() != 3) throw GitException("usage: git checkout <branch|commit_id>");
                std::string target = t[2];
                bool isNum = !target.empty();
                for (char c : target) if (!std::isdigit((unsigned char)c)) { isNum = false; break; }
                if (isNum) repo.checkoutCommit(std::stoi(target));
                else repo.checkoutBranch(target);
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "diff") {
                if (t.size() != 3) throw GitException("usage: git diff <file>");
                repo.diffFile(t[2]);
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "merge") {
                if (t.size() != 3) throw GitException("usage: git merge <branch>");
                repo.merge(t[2]);
            }
            else {
                throw GitException("unknown command: " + line);
            }
        } catch (const GitException& e) {
            std::cout << "Error: " << e.what() << "\n";
        } catch (const std::exception& e) {
            std::cout << "Error: " << e.what() << "\n";
        }
    }
    return 0;
}