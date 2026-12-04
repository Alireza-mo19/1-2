#pragma once

#include <string>
#include <vector>

#include "FileSystem.h"
#include "Git.h"

// The interactive shell: reads one command line at a time, runs it and prints the result.
class Shell {
public:
    void run();

private:
    struct StatusItem {
        std::string path;
        std::string change;
    };

    // Returns false when the shell must stop.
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
    void printSection(const std::string& title, const std::vector<StatusItem>& items,
                      bool showChange);

    // helpers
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
