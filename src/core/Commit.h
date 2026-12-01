#pragma once
#include <string>
#include <vector>
#include <map>

struct Commit {
    int id = 0;
    std::vector<int> parentIds;
    std::string message;
    std::string authorName;
    std::string authorEmail;
    std::string timestamp;
    std::map<std::string, std::vector<std::string>> snapshot;
};