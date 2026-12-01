#pragma once
#include <string>

struct Branch {
    std::string name;
    int headCommitId = 0;
};