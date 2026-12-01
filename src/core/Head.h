#pragma once
#include <string>

enum class HeadMode { Attached, Detached };

struct Head {
    HeadMode mode = HeadMode::Attached;
    std::string branchName;
    int commitId = 0;
};