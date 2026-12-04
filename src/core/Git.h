#pragma once

#include <string>
#include <vector>

// Author information used by every commit (system-wide, not per repository).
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

// One file inside a snapshot; the path is relative to the repository root.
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

// The staging area: what the next commit will contain.
class Index {
public:
    bool has(const std::vector<std::string>& path) const;
    const std::vector<std::string>* find(const std::vector<std::string>& path) const;
    void set(const std::vector<std::string>& path, const std::vector<std::string>& lines);
    void remove(const std::vector<std::string>& path);

    const std::vector<FileSnapshot>& entries() const { return entries_; }

private:
    std::vector<FileSnapshot> entries_;
};

// One commit: id, parent, author, date, message and the snapshot of its files.
class Commit {
public:
    Commit(int id, int parentId, const std::string& message, const std::string& authorName,
           const std::string& authorEmail, const std::string& date,
           const std::vector<FileSnapshot>& files)
        : id_(id), parentId_(parentId), message_(message), authorName_(authorName),
          authorEmail_(authorEmail), date_(date), files_(files) {}

    int id() const { return id_; }
    int parentId() const { return parentId_; }
    const std::string& message() const { return message_; }
    const std::string& authorName() const { return authorName_; }
    const std::string& authorEmail() const { return authorEmail_; }
    const std::string& date() const { return date_; }
    const std::vector<FileSnapshot>& files() const { return files_; }

private:
    int id_;
    int parentId_;
    std::string message_;
    std::string authorName_;
    std::string authorEmail_;
    std::string date_;
    std::vector<FileSnapshot> files_;
};

// One repository: where its root is, its branch, the staging area and the last commit snapshot.
class GitRepository {
public:
    explicit GitRepository(const std::vector<std::string>& rootPath);

    const std::vector<std::string>& rootPath() const { return rootPath_; }
    const std::string& branch() const { return branch_; }

    Index& index() { return index_; }

    bool headHas(const std::vector<std::string>& path) const;
    const std::vector<std::string>* headFile(const std::vector<std::string>& path) const;
    const std::vector<FileSnapshot>& head() const { return head_; }
    const std::vector<Commit>& commits() const { return commits_; }
    int lastCommitId() const { return commits_.empty() ? 0 : commits_.back().id(); }

    void addCommit(const Commit& commit);
    bool indexMatchesHead() const;

private:
    std::vector<std::string> rootPath_;
    std::string branch_;
    Index index_;
    std::vector<FileSnapshot> head_;   // files of the last commit
    std::vector<Commit> commits_;
};
