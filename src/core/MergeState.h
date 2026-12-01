#pragma once
#include <string>
#include <set>

struct MergeState {
    bool active = false;
    std::string targetBranch;
    int targetCommitId = 0;
    int baseCommitId = 0;
    std::set<std::string> conflictedFiles;
};