#include "FileSystem.h"

#include "CommandError.h"

// ---------------------------------------------------------------- Directory

Directory* Directory::findDirectory(const std::string& name) {
    for (std::size_t i = 0; i < dirs_.size(); ++i) {
        if (dirs_[i].name() == name) return &dirs_[i];
    }
    return nullptr;
}

File* Directory::findFile(const std::string& name) {
    for (std::size_t i = 0; i < files_.size(); ++i) {
        if (files_[i].name() == name) return &files_[i];
    }
    return nullptr;
}

bool Directory::contains(const std::string& name) {
    return findDirectory(name) != nullptr || findFile(name) != nullptr;
}

Directory* Directory::addDirectory(const std::string& name) {
    dirs_.push_back(Directory(name));
    return &dirs_.back();
}

File* Directory::addFile(const std::string& name) {
    files_.push_back(File(name));
    return &files_.back();
}

// ---------------------------------------------------------- VirtualFileSystem

std::string VirtualFileSystem::currentPath() const {
    if (cwd_.empty()) return "/";
    std::string path;
    for (std::size_t i = 0; i < cwd_.size(); ++i) path += "/" + cwd_[i];
    return path;
}

bool VirtualFileSystem::fileExists(const std::vector<std::string>& path) {
    if (path.empty()) return false;
    Directory* dir = directoryAt(parentOf(path));
    if (dir == nullptr) return false;
    return dir->findFile(path.back()) != nullptr;
}

bool VirtualFileSystem::directoryExists(const std::vector<std::string>& path) {
    return directoryAt(path) != nullptr;
}

std::vector<std::string> VirtualFileSystem::readFileAt(const std::vector<std::string>& path) {
    std::vector<std::string> lines;
    if (path.empty()) return lines;
    Directory* dir = directoryAt(parentOf(path));
    if (dir == nullptr) return lines;
    File* file = dir->findFile(path.back());
    if (file == nullptr) return lines;
    return file->lines();
}

// All files inside a directory and its subdirectories (full paths).
void VirtualFileSystem::collectFiles(const std::vector<std::string>& dirPath,
                                     std::vector<std::vector<std::string> >& out) {
    Directory* dir = directoryAt(dirPath);
    if (dir == nullptr) return;
    for (std::size_t i = 0; i < dir->files().size(); ++i) {
        std::vector<std::string> path = dirPath;
        path.push_back(dir->files()[i].name());
        out.push_back(path);
    }
    for (std::size_t i = 0; i < dir->directories().size(); ++i) {
        std::vector<std::string> path = dirPath;
        path.push_back(dir->directories()[i].name());
        collectFiles(path, out);
    }
}

void VirtualFileSystem::makeDirectory(const std::string& name) {
    if (!isValidName(name)) throw CommandError("mkdir: invalid directory name: " + name);
    Directory* dir = currentDirectory();
    if (dir->contains(name)) throw CommandError("mkdir: '" + name + "' already exists");
    dir->addDirectory(name);
}

void VirtualFileSystem::changeDirectory(const std::string& path) {
    std::vector<std::string> next;
    if (!path.empty() && path[0] == '/') {
        // absolute path: start again from the root
    } else {
        next = cwd_;
    }

    std::vector<std::string> parts = splitPath(path);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::string& part = parts[i];
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (!next.empty()) next.pop_back();
            continue;
        }
        Directory* dir = directoryAt(next);
        if (dir == nullptr || dir->findDirectory(part) == nullptr) {
            if (dir != nullptr && dir->findFile(part) != nullptr) {
                throw CommandError("cd: not a directory: " + path);
            }
            throw CommandError("cd: no such directory: " + path);
        }
        next.push_back(part);
    }
    cwd_ = next;
}

std::vector<std::string> VirtualFileSystem::listNames() {
    Directory* dir = currentDirectory();
    std::vector<std::string> names;
    for (std::size_t i = 0; i < dir->directories().size(); ++i) {
        names.push_back(dir->directories()[i].name());
    }
    for (std::size_t i = 0; i < dir->files().size(); ++i) {
        names.push_back(dir->files()[i].name());
    }
    sortNames(names);
    return names;
}

void VirtualFileSystem::createFile(const std::string& name) {
    if (!isValidName(name)) throw CommandError("touch: invalid file name: " + name);
    Directory* dir = currentDirectory();
    if (dir->contains(name)) throw CommandError("touch: '" + name + "' already exists");
    dir->addFile(name);
}

void VirtualFileSystem::writeFile(const std::string& name, const std::string& text) {
    if (!isValidName(name)) throw CommandError("echo: invalid file name: " + name);
    Directory* dir = currentDirectory();
    File* file = dir->findFile(name);
    if (file == nullptr) {
        if (dir->findDirectory(name) != nullptr) {
            throw CommandError("echo: '" + name + "' is a directory");
        }
        file = dir->addFile(name);
    }
    file->lines().clear();
    file->lines().push_back(text);
}

void VirtualFileSystem::appendFile(const std::string& name, const std::string& text) {
    if (!isValidName(name)) throw CommandError("echo: invalid file name: " + name);
    Directory* dir = currentDirectory();
    File* file = dir->findFile(name);
    if (file == nullptr) {
        if (dir->findDirectory(name) != nullptr) {
            throw CommandError("echo: '" + name + "' is a directory");
        }
        file = dir->addFile(name);
    }
    file->lines().push_back(text);
}

std::vector<std::string> VirtualFileSystem::readFile(const std::string& name) {
    if (!isValidName(name)) throw CommandError("cat: invalid file name: " + name);
    Directory* dir = currentDirectory();
    File* file = dir->findFile(name);
    if (file == nullptr) {
        if (dir->findDirectory(name) != nullptr) {
            throw CommandError("cat: '" + name + "' is a directory");
        }
        throw CommandError("cat: no such file: " + name);
    }
    return file->lines();
}

void VirtualFileSystem::removeFile(const std::string& name) {
    if (!isValidName(name)) throw CommandError("rm: invalid file name: " + name);
    Directory* dir = currentDirectory();
    std::vector<File>& files = dir->files();
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].name() == name) {
            files.erase(files.begin() + i);
            return;
        }
    }
    if (dir->findDirectory(name) != nullptr) {
        throw CommandError("rm: '" + name + "' is a directory");
    }
    throw CommandError("rm: no such file: " + name);
}

Directory* VirtualFileSystem::currentDirectory() {
    return directoryAt(cwd_);
}

// Walks from the root through the given list of names.
Directory* VirtualFileSystem::directoryAt(const std::vector<std::string>& path) {
    Directory* dir = &root_;
    for (std::size_t i = 0; i < path.size(); ++i) {
        Directory* next = dir->findDirectory(path[i]);
        if (next == nullptr) return nullptr;
        dir = next;
    }
    return dir;
}

bool VirtualFileSystem::isValidName(const std::string& name) {
    if (name.empty() || name == "." || name == "..") return false;
    for (std::size_t i = 0; i < name.size(); ++i) {
        char c = name[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
        if (!ok) return false;
    }
    return true;
}

std::vector<std::string> VirtualFileSystem::splitPath(const std::string& path) {
    std::vector<std::string> parts;
    std::string current;
    for (std::size_t i = 0; i < path.size(); ++i) {
        if (path[i] == '/') {
            parts.push_back(current);
            current.clear();
        } else {
            current += path[i];
        }
    }
    parts.push_back(current);
    return parts;
}

// Simple selection sort, ascending by ASCII code.
void VirtualFileSystem::sortNames(std::vector<std::string>& names) {
    for (std::size_t i = 0; i + 1 < names.size(); ++i) {
        std::size_t smallest = i;
        for (std::size_t j = i + 1; j < names.size(); ++j) {
            if (names[j] < names[smallest]) smallest = j;
        }
        if (smallest != i) {
            std::string temp = names[i];
            names[i] = names[smallest];
            names[smallest] = temp;
        }
    }
}

std::vector<std::string> VirtualFileSystem::parentOf(const std::vector<std::string>& path) {
    std::vector<std::string> parent;
    for (std::size_t i = 0; i + 1 < path.size(); ++i) parent.push_back(path[i]);
    return parent;
}
