#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>

#include "GitException.h"
#include "Commit.h"
#include "Branch.h"
#include "Head.h"
#include "MergeState.h"

class Repository {
public:
    bool isInitialized = false;
    std::map<int, Commit> commits;
    std::map<std::string, Branch> branches;
    Head head;
    int nextCommitId = 1;

    std::string userName;
    std::string userEmail;

    std::map<std::string, std::vector<std::string>> staging;
    std::map<std::string, std::vector<std::string>> working;

    MergeState mergeState;

    void init();
    int currentHeadCommitId() const;
    static bool isValidBranchName(const std::string& name);
    bool isAncestor(int a, int b) const;
    std::set<int> allAncestors(int id) const;
    int findMergeBase(int a, int b) const;
    std::map<std::string, std::vector<std::string>> getSnapshot(int id) const;
    bool hasUncommittedChanges() const;

    void status() const;
    void listBranches() const;
    void createBranch(const std::string& name);
    void deleteBranch(const std::string& name);
    void addFile(const std::string& path, const std::vector<std::string>& content);
    void writeFile(const std::string& path, const std::vector<std::string>& content);
    void rmFile(const std::string& path);
    void commit(const std::string& message);
    void log() const;
    void checkoutBranch(const std::string& name);
    void checkoutCommit(int commitId);
    void diffFile(const std::string& path);
    void merge(const std::string& targetBranch);
};