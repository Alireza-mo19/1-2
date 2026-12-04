#include "Git.h"

// --------------------------------------------------------------------- Index

bool Index::has(const std::vector<std::string>& path) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].path() == path) return true;
    }
    return false;
}

const std::vector<std::string>* Index::find(const std::vector<std::string>& path) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].path() == path) return &entries_[i].lines();
    }
    return nullptr;
}

void Index::set(const std::vector<std::string>& path, const std::vector<std::string>& lines) {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].path() == path) {
            entries_[i] = FileSnapshot(path, lines);
            return;
        }
    }
    entries_.push_back(FileSnapshot(path, lines));
}

void Index::remove(const std::vector<std::string>& path) {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].path() == path) {
            entries_.erase(entries_.begin() + i);
            return;
        }
    }
}

// ------------------------------------------------------------- GitRepository

GitRepository::GitRepository(const std::vector<std::string>& rootPath)
    : rootPath_(rootPath), branch_("main") {}

bool GitRepository::headHas(const std::vector<std::string>& path) const {
    for (std::size_t i = 0; i < head_.size(); ++i) {
        if (head_[i].path() == path) return true;
    }
    return false;
}

const std::vector<std::string>* GitRepository::headFile(const std::vector<std::string>& path) const {
    for (std::size_t i = 0; i < head_.size(); ++i) {
        if (head_[i].path() == path) return &head_[i].lines();
    }
    return nullptr;
}

void GitRepository::addCommit(const Commit& commit) {
    commits_.push_back(commit);
    head_ = commit.files();
}

bool GitRepository::indexMatchesHead() const {
    if (index_.entries().size() != head_.size()) return false;
    for (std::size_t i = 0; i < index_.entries().size(); ++i) {
        const std::vector<std::string>* lines = headFile(index_.entries()[i].path());
        if (lines == nullptr) return false;
        if (*lines != index_.entries()[i].lines()) return false;
    }
    return true;
}
