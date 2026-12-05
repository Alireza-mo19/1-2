#pragma once

#include <string>
#include <vector>

class GitConfig {
public:
    void setName(const std::string& name) { name_ = name; }
    void setEmail(const std::string& email) { email_ = email; }
    const std::string& name() const { return name_; }
    const std::string& email() const { return email_; }
    bool hasName() const { return !name_.empty(); }
    bool hasEmail() const { return !email_.empty(); }
private:
    std::string name_;
    std::string email_;
};

class FileSnapshot {
public:
    FileSnapshot(const std::vector<std::string>& path, const std::vector<std::string>& lines)
        : path_(path), lines_(lines) {}
    const std::vector<std::string>& path() const { return path_; }
    const std::vector<std::string>& lines() const { return lines_; }
private:
    std::vector<std::string> path_;
    std::vector<std::string> lines_;
};

class Index {
public:
    bool has(const std::vector<std::string>& path) const;
    const std::vector<std::string>* find(const std::vector<std::string>& path) const;
    void set(const std::vector<std::string>& path, const std::vector<std::string>& lines);
    void remove(const std::vector<std::string>& path);
    void clear();
    const std::vector<FileSnapshot>& entries() const { return entries_; }
private:
    std::vector<FileSnapshot> entries_;
};

class Commit {
public:
    Commit(int id, const std::vector<int>& parentIds, const std::string& message, 
           const std::string& authorName, const std::string& authorEmail, 
           const std::string& date, const std::vector<FileSnapshot>& files)
        : id_(id), parentIds_(parentIds), message_(message), authorName_(authorName),
          authorEmail_(authorEmail), date_(date), files_(files) {}
    int id() const { return id_; }
    const std::vector<int>& parentIds() const { return parentIds_; }
    const std::string& message() const { return message_; }
    const std::string& authorName() const { return authorName_; }
    const std::string& authorEmail() const { return authorEmail_; }
    const std::string& date() const { return date_; }
    const std::vector<FileSnapshot>& files() const { return files_; }
private:
    int id_;
    std::vector<int> parentIds_;
    std::string message_;
    std::string authorName_;
    std::string authorEmail_;
    std::string date_;
    std::vector<FileSnapshot> files_;
};

class Branch {
public:
    Branch(const std::string& name, int headId) : name_(name), headCommitId_(headId) {}
    const std::string& name() const { return name_; }
    int headCommitId() const { return headCommitId_; }
    void setHeadCommitId(int id) { headCommitId_ = id; }
private:
    std::string name_;
    int headCommitId_;
};

class GitRepository {
public:
    explicit GitRepository(const std::vector<std::string>& rootPath);
    const std::vector<std::string>& rootPath() const { return rootPath_; }
    std::vector<Branch>& branches() { return branches_; }
    const std::vector<Branch>& branches() const { return branches_; }
    int currentBranchIndex() const { return currentBranchIndex_; }
    void setCurrentBranchIndex(int index) { currentBranchIndex_ = index; }
    
    bool isDetached() const { return isDetached_; }
    int detachedCommitId() const { return detachedCommitId_; }
    void setDetached(bool detached, int commitId = 0) { isDetached_ = detached; detachedCommitId_ = commitId; }
    bool isMerging() const { return isMerging_; }
    void setMerging(bool merging) { isMerging_ = merging; }
    int mergeTargetId() const { return mergeTargetId_; }
    void setMergeTargetId(int id) { mergeTargetId_ = id; }

    Index& index() { return index_; }
    const Index& index() const { return index_; }
    bool headHas(const std::vector<std::string>& path) const;
    const std::vector<std::string>* headFile(const std::vector<std::string>& path) const;
    std::vector<FileSnapshot> head() const;
    const std::vector<Commit>& commits() const { return commits_; }
    
    int currentHeadCommitId() const;
    int lastCommitId() const { return commits_.empty() ? 0 : commits_.back().id(); }
    const Commit* findCommit(int id) const;
    void addCommit(const Commit& commit);
    bool indexMatchesHead() const;
    std::string currentBranchName() const;

private:
    std::vector<std::string> rootPath_;
    std::vector<Branch> branches_;
    int currentBranchIndex_;
    bool isDetached_;
    int detachedCommitId_;
    bool isMerging_;
    int mergeTargetId_;
    Index index_;
    std::vector<Commit> commits_;
    std::vector<FileSnapshot> getSnapshotOf(int commitId) const;
};