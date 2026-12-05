#pragma once

#include <string>
#include <vector>

#include "FileSystem.h"
#include "Git.h"

class Shell {
public:
    void run();

private:
    struct StatusItem {
        std::string path;
        std::string change;
    };

    bool execute(const std::string& line);
    static void requireArgCount(const std::string& command,
                                const std::vector<std::string>& args,
                                std::size_t expected);
    bool executeGit(const std::vector<std::string>& args);

    // staging area
    void stageFile(GitRepository& repo, const std::string& name);
    void stageAll(GitRepository& repo);
    void unstageFile(GitRepository& repo, const std::string& name);

    // commits and output
    void commitChanges(GitRepository& repo, const std::string& message);
    bool workingTreeIsClean(GitRepository& repo);
    void printLog(GitRepository& repo);
    void printStatus(GitRepository& repo);
    void printSection(const std::string& title, const std::vector<StatusItem>& items, bool showChange);

    // Phase 2 Commands
    void branchCommand(GitRepository& repo, const std::vector<std::string>& args);
    void checkoutCommand(GitRepository& repo, const std::vector<std::string>& args);
    void diffCommand(GitRepository& repo, const std::vector<std::string>& args);
    void mergeCommand(GitRepository& repo, const std::vector<std::string>& args);

    // Phase 2 Helpers
    bool hasUncommittedChanges(GitRepository& repo);
    void restoreWorkspace(GitRepository& repo, const std::vector<FileSnapshot>& snapshot);
    void syncIndex(GitRepository& repo, const std::vector<FileSnapshot>& snapshot);
    void checkUntrackedCollisions(GitRepository& repo, const std::vector<FileSnapshot>& snapshot);
    void writeFileAt(const std::vector<std::string>& absPath, const std::vector<std::string>& lines);
    int findMergeBase(GitRepository& repo, int a, int b);
    void collectAncestors(GitRepository& repo, int id, std::vector<int>& out);
    static bool isValidBranchName(const std::string& name);
    // General helpers
    static std::string joinPath(const std::vector<std::string>& parts);
    static void sortStatusItems(std::vector<StatusItem>& items);
    static std::string currentTime();
    static std::vector<std::string> relativePath(const std::vector<std::string>& root,
                                                 const std::vector<std::string>& path);
    int currentRepositoryIndex() const;
    static bool isPrefix(const std::vector<std::string>& prefix,
                         const std::vector<std::string>& path);

    VirtualFileSystem fs_;
    GitConfig config_;
    std::vector<GitRepository> repositories_;
};