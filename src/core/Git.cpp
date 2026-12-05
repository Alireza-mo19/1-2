#include "Git.h"

bool Index::has(const std::vector<std::string>& path) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) if (entries_[i].path() == path) return true;
    return false;
}
const std::vector<std::string>* Index::find(const std::vector<std::string>& path) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) if (entries_[i].path() == path) return &entries_[i].lines();
    return nullptr;
}
void Index::set(const std::vector<std::string>& path, const std::vector<std::string>& lines) {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].path() == path) { entries_[i] = FileSnapshot(path, lines); return; }
    }
    entries_.push_back(FileSnapshot(path, lines));
}
void Index::remove(const std::vector<std::string>& path) {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].path() == path) { entries_.erase(entries_.begin() + i); return; }
    }
}

void Index::clear() {
    entries_.clear();
}

GitRepository::GitRepository(const std::vector<std::string>& rootPath)
    : rootPath_(rootPath), currentBranchIndex_(0), isDetached_(false), 
      detachedCommitId_(0), isMerging_(false), mergeTargetId_(0) {
    branches_.push_back(Branch("main", 0));
}

int GitRepository::currentHeadCommitId() const {
    if (isDetached_) return detachedCommitId_;
    if (currentBranchIndex_ >= 0 && currentBranchIndex_ < (int)branches_.size())
        return branches_[currentBranchIndex_].headCommitId();
    return 0;
}

std::string GitRepository::currentBranchName() const {
    if (isDetached_) return "HEAD detached";
    if (currentBranchIndex_ >= 0 && currentBranchIndex_ < (int)branches_.size())
        return branches_[currentBranchIndex_].name();
    return "main";
}

const Commit* GitRepository::findCommit(int id) const {
    for (std::size_t i = 0; i < commits_.size(); ++i) if (commits_[i].id() == id) return &commits_[i];
    return nullptr;
}

std::vector<FileSnapshot> GitRepository::getSnapshotOf(int commitId) const {
    if (commitId == 0) return std::vector<FileSnapshot>();
    const Commit* c = findCommit(commitId);
    if (c) return c->files();
    return std::vector<FileSnapshot>();
}

std::vector<FileSnapshot> GitRepository::head() const {
    return getSnapshotOf(currentHeadCommitId());
}

bool GitRepository::headHas(const std::vector<std::string>& path) const {
    std::vector<FileSnapshot> snap = head();
    for (std::size_t i = 0; i < snap.size(); ++i) if (snap[i].path() == path) return true;
    return false;
}

const std::vector<std::string>* GitRepository::headFile(const std::vector<std::string>& path) const {
    std::vector<FileSnapshot> snap = head();
    for (std::size_t i = 0; i < snap.size(); ++i) if (snap[i].path() == path) return &snap[i].lines();
    return nullptr;
}

void GitRepository::addCommit(const Commit& commit) {
    commits_.push_back(commit);
    if (!isDetached_ && currentBranchIndex_ >= 0) {
        branches_[currentBranchIndex_].setHeadCommitId(commit.id());
    }
}

bool GitRepository::indexMatchesHead() const {
    std::vector<FileSnapshot> snap = head();
    if (index_.entries().size() != snap.size()) return false;
    for (std::size_t i = 0; i < index_.entries().size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < snap.size(); ++j) {
            if (snap[j].path() == index_.entries()[i].path()) {
                if (snap[j].lines() == index_.entries()[i].lines()) found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}