// main.cpp - Git/GitHub simulator (phase 1)
#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include <ctime>

namespace {

// Every user-facing error is thrown with this type and caught in the shell loop.
class CommandError : public std::runtime_error {
public:
    explicit CommandError(const std::string& message) : std::runtime_error(message) {}
};

// A text file: only its name and its lines are stored.
class File {
public:
    explicit File(const std::string& name) : name_(name) {}

    const std::string& name() const { return name_; }

    std::vector<std::string>& lines() { return lines_; }
    const std::vector<std::string>& lines() const { return lines_; }

private:
    std::string name_;
    std::vector<std::string> lines_;
};

// A directory: a name plus its child directories and files.
class Directory {
public:
    explicit Directory(const std::string& name) : name_(name) {}

    const std::string& name() const { return name_; }

    Directory* findDirectory(const std::string& name) {
        for (std::size_t i = 0; i < dirs_.size(); ++i) {
            if (dirs_[i].name() == name) return &dirs_[i];
        }
        return nullptr;
    }

    File* findFile(const std::string& name) {
        for (std::size_t i = 0; i < files_.size(); ++i) {
            if (files_[i].name() == name) return &files_[i];
        }
        return nullptr;
    }

    bool contains(const std::string& name) {
        return findDirectory(name) != nullptr || findFile(name) != nullptr;
    }

    Directory* addDirectory(const std::string& name) {
        dirs_.push_back(Directory(name));
        return &dirs_.back();
    }

    File* addFile(const std::string& name) {
        files_.push_back(File(name));
        return &files_.back();
    }

    std::vector<Directory>& directories() { return dirs_; }
    std::vector<File>& files() { return files_; }

private:
    std::string name_;
    std::vector<Directory> dirs_;
    std::vector<File> files_;
};

// The whole in-memory tree plus the current working directory.
class VirtualFileSystem {
public:
    VirtualFileSystem() : root_("/") {}

    // "/" for the root, "/a/b" for a nested directory.
    std::string currentPath() const {
        if (cwd_.empty()) return "/";
        std::string path;
        for (std::size_t i = 0; i < cwd_.size(); ++i) path += "/" + cwd_[i];
        return path;
    }
    const std::vector<std::string>& currentDirectoryPath() const { return cwd_; }
        bool fileExists(const std::vector<std::string>& path) {
        if (path.empty()) return false;
        Directory* dir = directoryAt(parentOf(path));
        if (dir == nullptr) return false;
        return dir->findFile(path.back()) != nullptr;
    }

    bool directoryExists(const std::vector<std::string>& path) {
        return directoryAt(path) != nullptr;
    }

    std::vector<std::string> readFileAt(const std::vector<std::string>& path) {
        std::vector<std::string> lines;
        if (path.empty()) return lines;
        Directory* dir = directoryAt(parentOf(path));
        if (dir == nullptr) return lines;
        File* file = dir->findFile(path.back());
        if (file == nullptr) return lines;
        return file->lines();
    }
        // All files inside a directory and its subdirectories (full paths).
    void collectFiles(const std::vector<std::string>& dirPath,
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
    void makeDirectory(const std::string& name) {
        if (!isValidName(name)) throw CommandError("mkdir: invalid directory name: " + name);
        Directory* dir = currentDirectory();
        if (dir->contains(name)) throw CommandError("mkdir: '" + name + "' already exists");
        dir->addDirectory(name);
    }
    void changeDirectory(const std::string& path) {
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
        std::vector<std::string>
        listNames() {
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
    void createFile(const std::string& name) {
        if (!isValidName(name)) throw CommandError("touch: invalid file name: " + name);
        Directory* dir = currentDirectory();
        if (dir->contains(name)) throw CommandError("touch: '" + name + "' already exists");
        dir->addFile(name);
    }
        void writeFile(const std::string& name, const std::string& text) {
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

    void appendFile(const std::string& name, const std::string& text) {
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
        std::vector<std::string> readFile(const std::string& name) {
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
    void removeFile(const std::string& name) {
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
private:
        Directory* currentDirectory() {
        return directoryAt(cwd_);
    }

    // Walks from the root through the given list of names.
    Directory* directoryAt(const std::vector<std::string>& path) {
        Directory* dir = &root_;
        for (std::size_t i = 0; i < path.size(); ++i) {
            Directory* next = dir->findDirectory(path[i]);
            if (next == nullptr) return nullptr;
            dir = next;
        }
        return dir;
    }

    static bool isValidName(const std::string& name) {
        if (name.empty() || name == "." || name == "..") return false;
        for (std::size_t i = 0; i < name.size(); ++i) {
            char c = name[i];
            bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                      (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
            if (!ok) return false;
        }
        return true;
    }
        static std::vector<std::string> splitPath(const std::string& path) {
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
    static void sortNames(std::vector<std::string>& names) {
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
    static std::vector<std::string> parentOf(const std::vector<std::string>& path) {
        std::vector<std::string> parent;
        for (std::size_t i = 0; i + 1 < path.size(); ++i) parent.push_back(path[i]);
        return parent;
    }
    Directory root_;
    std::vector<std::string> cwd_;  // empty means the root directory
};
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
// One repository: where its root is and which branch HEAD points to.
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
    bool has(const std::vector<std::string>& path) const {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].path() == path) return true;
        }
        return false;
    }

    const std::vector<std::string>* find(const std::vector<std::string>& path) const {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].path() == path) return &entries_[i].lines();
        }
        return nullptr;
    }

    void set(const std::vector<std::string>& path, const std::vector<std::string>& lines) {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].path() == path) {
                entries_[i] = FileSnapshot(path, lines);
                return;
            }
        }
        entries_.push_back(FileSnapshot(path, lines));
    }

    void remove(const std::vector<std::string>& path) {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].path() == path) {
                entries_.erase(entries_.begin() + i);
                return;
            }
        }
    }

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
class GitRepository {
public:
    explicit GitRepository(const std::vector<std::string>& rootPath)
        : rootPath_(rootPath), branch_("main") {}

    const std::vector<std::string>& rootPath() const { return rootPath_; }
    const std::string& branch() const { return branch_; }
    Index& index() { return index_; }
    bool headHas(const std::vector<std::string>& path) const {
        for (std::size_t i = 0; i < head_.size(); ++i) {
            if (head_[i].path() == path) return true;
        }
        return false;
    }

    const std::vector<std::string>* headFile(const std::vector<std::string>& path) const {
        for (std::size_t i = 0; i < head_.size(); ++i) {
            if (head_[i].path() == path) return &head_[i].lines();
        }
        return nullptr;
    }
        const std::vector<FileSnapshot>& head() const { return head_; }
    const std::vector<Commit>& commits() const { return commits_; }
    int lastCommitId() const { return commits_.empty() ? 0 : commits_.back().id(); }

    void addCommit(const Commit& commit) {
        commits_.push_back(commit);
        head_ = commit.files();
    }

    bool indexMatchesHead() const {
        if (index_.entries().size() != head_.size()) return false;
        for (std::size_t i = 0; i < index_.entries().size(); ++i) {
            const std::vector<std::string>* lines = headFile(index_.entries()[i].path());
            if (lines == nullptr) return false;
            if (*lines != index_.entries()[i].lines()) return false;
        }
        return true;
    }
private:
    std::vector<std::string> rootPath_;
    std::string branch_;
    Index index_;
    std::vector<FileSnapshot> head_;   // files of the last commit
    std::vector<Commit> commits_;
};
// Splits a command line into tokens.
// Double quotes group a text with spaces into one token, and > / >> become tokens.
class CommandLine {
public:
    static std::vector<std::string> tokenize(const std::string& line) {
        std::vector<std::string> tokens;
        std::string current;
        bool inQuotes = false;
        bool tokenStarted = false;

        for (std::size_t i = 0; i < line.size(); ++i) {
            char c = line[i];

            if (inQuotes) {
                if (c == '"') inQuotes = false;
                else current += c;
                continue;
            }

            if (c == '"') {
                inQuotes = true;
                tokenStarted = true;
            } else if (c == ' ' || c == '\t') {
                pushToken(tokens, current, tokenStarted);
            } else if (c == '>') {
                pushToken(tokens, current, tokenStarted);
                if (i + 1 < line.size() && line[i + 1] == '>') {
                    tokens.push_back(">>");
                    ++i;
                } else {
                    tokens.push_back(">");
                }
            } else {
                current += c;
                tokenStarted = true;
            }
        }

        if (inQuotes) throw CommandError("syntax error: unterminated double quote");
        pushToken(tokens, current, tokenStarted);
        return tokens;
    }

private:
    static void pushToken(std::vector<std::string>& tokens,
                          std::string& current,
                          bool& tokenStarted) {
        if (!tokenStarted) return;
        tokens.push_back(current);
        current.clear();
        tokenStarted = false;
    }
};

class Shell {
public:
    void run() {
        std::string line;
        bool running = true;

        while (running) {
            std::cout << "$ " << std::flush;
            if (!std::getline(std::cin, line)) break;   // end of input closes the program
            try {
                running = execute(line);
            } catch (const CommandError& error) {
                std::cout << "error: " << error.what() << std::endl;
            }
        }
    }

private:
    // Returns false when the shell must stop.
    bool execute(const std::string& line) {
        std::vector<std::string> tokens = CommandLine::tokenize(line);
        if (tokens.empty()) return true;

        const std::string& command = tokens[0];
        std::vector<std::string> args(tokens.begin() + 1, tokens.end());

        if (command == "exit") {
            requireArgCount(command, args, 0);
            return false;
        }
        if (command == "pwd") {
            requireArgCount(command, args, 0);
            std::cout << fs_.currentPath() << std::endl;
            return true;
        }
            if (command == "mkdir") {
            requireArgCount(command, args, 1);
            fs_.makeDirectory(args[0]);
            return true;
        }
        if (command == "cd") {
            requireArgCount(command, args, 1);
            fs_.changeDirectory(args[0]);
            return true;
        }
        if (command == "ls") {
            requireArgCount(command, args, 0);
            std::vector<std::string> names = fs_.listNames();
            for (std::size_t i = 0; i < names.size(); ++i) std::cout << names[i] << std::endl;
            return true;
        }
        if (command == "touch") {
            requireArgCount(command, args, 1);
            fs_.createFile(args[0]);
            return true;
        }
        if (command == "echo") {
            if (args.size() != 3 || (args[1] != ">" && args[1] != ">>")) {
                throw CommandError("echo: usage: echo \"TEXT\" > FILE   or   echo \"TEXT\" >> FILE");
            }
            if (args[1] == ">") fs_.writeFile(args[2], args[0]);
            else fs_.appendFile(args[2], args[0]);
            return true;
        }
        if (command == "cat") {
            requireArgCount(command, args, 1);
            std::vector<std::string> lines = fs_.readFile(args[0]);
            for (std::size_t i = 0; i < lines.size(); ++i) std::cout << lines[i] << std::endl;
            return true;
        }
        if (command == "rm") {
            requireArgCount(command, args, 1);
            fs_.removeFile(args[0]);
            return true;
        }
        if (command == "git") return executeGit(args);
        throw CommandError("command not found: " + command);
    }

    static void requireArgCount(const std::string& command,
                                const std::vector<std::string>& args,
                                std::size_t expected) {
        if (args.size() == expected) return;
        std::string message = command + " expects " + std::to_string(expected) + " argument";
        if (expected != 1) message += "s";
        throw CommandError(message);
    }
    bool executeGit(const std::vector<std::string>& args) {
        if (args.empty()) throw CommandError("git: missing subcommand");
        const std::string& sub = args[0];

        if (sub == "config") {
            if (args.size() != 3) {
                throw CommandError("git config: usage: git config <user.name|user.email> \"<VALUE>\"");
            }
            if (args[1] == "user.name") config_.setName(args[2]);
            else if (args[1] == "user.email") config_.setEmail(args[2]);
            else throw CommandError("git config: unsupported key: " + args[1]);
            return true;
        }
        if (sub == "init") {
            if (args.size() != 1) throw CommandError("git init: takes no arguments");
            if (currentRepositoryIndex() >= 0) {
                throw CommandError("git init: a repository already exists here or in a parent directory");
            }
            repositories_.push_back(GitRepository(fs_.currentDirectoryPath()));
            std::cout << "Initialized empty Git repository in " << fs_.currentPath() << std::endl;
            return true;
        }
        int repoIndex = currentRepositoryIndex();
        if (repoIndex < 0) throw CommandError("git " + sub + ": not a git repository");
        GitRepository& repo = repositories_[repoIndex];

        if (sub == "add") {
            if (args.size() != 2) throw CommandError("git add: usage: git add <FILE_NAME> | git add .");
            if (args[1] == ".") stageAll(repo);
            else stageFile(repo, args[1]);
            return true;
        }
        if (sub == "reset") {
            if (args.size() != 2) throw CommandError("git reset: usage: git reset <FILE_NAME>");
            unstageFile(repo, args[1]);
            return true;
        }
        if (sub == "log") {
            if (args.size() != 1) throw CommandError("git log: takes no arguments");
            printLog(repo);
            return true;
        }
        if (sub == "status") {
            if (args.size() != 1) throw CommandError("git status: takes no arguments");
            printStatus(repo);
            return true;
        }
        if (sub == "commit") {
            if (args.size() != 3 || args[1] != "-m") {
                throw CommandError("git commit: usage: git commit -m \"<MESSAGE>\"");
            }
            commitChanges(repo, args[2]);
            return true;
        }
        throw CommandError("git: unknown command: " + sub);
    }
        void stageFile(GitRepository& repo, const std::string& name) {
        std::vector<std::string> absPath = fs_.currentDirectoryPath();
        absPath.push_back(name);
        std::vector<std::string> relPath = relativePath(repo.rootPath(), absPath);

        if (fs_.fileExists(absPath)) {
            repo.index().set(relPath, fs_.readFileAt(absPath));
            return;
        }
        if (fs_.directoryExists(absPath)) {
            throw CommandError("git add: '" + name + "' is a directory (use git add .)");
        }
        if (repo.index().has(relPath)) {
            repo.index().remove(relPath);   // a tracked file was deleted from the working directory
            return;
        }
        throw CommandError("git add: pathspec did not match any files: " + name);
    }
            void unstageFile(GitRepository& repo, const std::string& name) {
        
                std::vector<std::string> absPath = fs_.currentDirectoryPath();
        absPath.push_back(name);
        std::vector<std::string> relPath = relativePath(repo.rootPath(), absPath);

        if (repo.headHas(relPath)) {
            repo.index().set(relPath, *repo.headFile(relPath));
            return;
        }
        if (repo.index().has(relPath)) {
            repo.index().remove(relPath);
            return;
        }
        throw CommandError("git reset: '" + name + "' does not match any tracked file");
    }
        void printLog(GitRepository& repo) {
        if (repo.commits().empty()) throw CommandError("git log: no commits yet");

        std::size_t lastIndex = repo.commits().size() - 1;
        for (std::size_t i = repo.commits().size(); i > 0; --i) {
            const Commit& commit = repo.commits()[i - 1];
            if (i - 1 != lastIndex) std::cout << std::endl;
            std::cout << "commit " << commit.id() << std::endl;
            std::cout << "Author: " << commit.authorName() << " <" << commit.authorEmail() << ">"
                      << std::endl;
            std::cout << "Date: " << commit.date() << std::endl;
            std::cout << std::endl;
            std::cout << "    " << commit.message() << std::endl;
        }
    }
    void printStatus(GitRepository& repo) {
        std::cout << "On branch " << repo.branch() << std::endl;

        std::vector<StatusItem> staged;
        std::vector<StatusItem> modified;
        std::vector<StatusItem> untracked;
        // The staging area compared with the last commit.
        for (std::size_t i = 0; i < repo.index().entries().size(); ++i) {
            const FileSnapshot& entry = repo.index().entries()[i];
            const std::vector<std::string>* headLines = repo.headFile(entry.path());
            StatusItem item;
            item.path = joinPath(entry.path());
            if (headLines == nullptr) item.change = "new file";
            else if (*headLines != entry.lines()) item.change = "modified";
            else continue;
            staged.push_back(item);
        }
        for (std::size_t i = 0; i < repo.head().size(); ++i) {
            if (repo.index().has(repo.head()[i].path())) continue;
            StatusItem item;
            item.path = joinPath(repo.head()[i].path());
            item.change = "deleted";
            staged.push_back(item);
        }
        sortStatusItems(staged);
        printSection("Staged changes:", staged, true);
                // The working directory compared with the staging area.
        for (std::size_t i = 0; i < repo.index().entries().size(); ++i) {
            const FileSnapshot& entry = repo.index().entries()[i];
            std::vector<std::string> absPath = repo.rootPath();
            for (std::size_t j = 0; j < entry.path().size(); ++j) {
                absPath.push_back(entry.path()[j]);
            }
            StatusItem item;
            item.path = joinPath(entry.path());
            if (!fs_.fileExists(absPath)) {
                item.change = "deleted";
            } else if (fs_.readFileAt(absPath) != entry.lines()) {
                item.change = "modified";
            } else {
                continue;
            }
            modified.push_back(item);
        }
        sortStatusItems(modified);
        printSection("Modified (not staged):", modified, true);
                // Files on disk that are not in the staging area.
        std::vector<std::vector<std::string> > files;
        fs_.collectFiles(repo.rootPath(), files);
        for (std::size_t i = 0; i < files.size(); ++i) {
            std::vector<std::string> relPath = relativePath(repo.rootPath(), files[i]);
            if (repo.index().has(relPath)) continue;
            StatusItem item;
            item.path = joinPath(relPath);
            untracked.push_back(item);
        }
        sortStatusItems(untracked);
        printSection("Untracked files:", untracked, false);
            if (staged.empty() && modified.empty() && untracked.empty()) {
            std::cout << "nothing to commit, working tree clean" << std::endl;
        }
    }

    struct StatusItem {
        std::string path;
        std::string change;
    };

    static std::string joinPath(const std::vector<std::string>& parts) {
        std::string text;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (i > 0) text += "/";
            text += parts[i];
        }
        return text;
    }

    static void sortStatusItems(std::vector<StatusItem>& items) {
        for (std::size_t i = 0; i + 1 < items.size(); ++i) {
            std::size_t smallest = i;
            for (std::size_t j = i + 1; j < items.size(); ++j) {
                if (items[j].path < items[smallest].path) smallest = j;
            }
            if (smallest != i) {
                StatusItem temp = items[i];
                items[i] = items[smallest];
                items[smallest] = temp;
            }
        }
    }

    void printSection(const std::string& title, const std::vector<StatusItem>& items,
                      bool showChange) {
        if (items.empty()) return;
        std::cout << std::endl << title << std::endl;
        for (std::size_t i = 0; i < items.size(); ++i) {
            std::cout << "    ";
            if (showChange) std::cout << items[i].change << ": ";
            std::cout << items[i].path << std::endl;
        }
    }
        void stageAll(GitRepository& repo) {
        std::vector<std::string> cwd = fs_.currentDirectoryPath();
        std::vector<std::vector<std::string> > files;
        fs_.collectFiles(cwd, files);
        for (std::size_t i = 0; i < files.size(); ++i) {
            repo.index().set(relativePath(repo.rootPath(), files[i]), fs_.readFileAt(files[i]));
        }

        // Files that are still in the index but no longer on disk were deleted.
        std::vector<std::string> cwdRel = relativePath(repo.rootPath(), cwd);
        std::vector<std::vector<std::string> > deleted;
        for (std::size_t i = 0; i < repo.index().entries().size(); ++i) {
            const std::vector<std::string>& entryPath = repo.index().entries()[i].path();
            if (!isPrefix(cwdRel, entryPath)) continue;
            std::vector<std::string> absPath = repo.rootPath();
            for (std::size_t j = 0; j < entryPath.size(); ++j) absPath.push_back(entryPath[j]);
            if (!fs_.fileExists(absPath)) deleted.push_back(entryPath);
        }
        for (std::size_t i = 0; i < deleted.size(); ++i) repo.index().remove(deleted[i]);
    }
        void commitChanges(GitRepository& repo, const std::string& message) {
        if (!config_.hasName() || !config_.hasEmail()) {
            throw CommandError("git commit: user identity is not set (use git config user.name / user.email)");
        }
        if (repo.indexMatchesHead()) {
            if (workingTreeIsClean(repo)) {
                std::cout << "nothing to commit, working tree clean" << std::endl;
            } else {
                std::cout << "no changes added to commit" << std::endl;
            }
            return;
        }

        int id = repo.lastCommitId() + 1;
        Commit commit(id, repo.lastCommitId(), message, config_.name(), config_.email(),
                      currentTime(), repo.index().entries());
        repo.addCommit(commit);
        std::cout << "[" << repo.branch() << " " << id << "] " << message << std::endl;
    }
        // True when no file under the repository differs from the last commit.
    bool workingTreeIsClean(GitRepository& repo) {
        std::vector<std::vector<std::string> > files;
        fs_.collectFiles(repo.rootPath(), files);
        for (std::size_t i = 0; i < files.size(); ++i) {
            const std::vector<std::string>* headLines =
                repo.headFile(relativePath(repo.rootPath(), files[i]));
            if (headLines == nullptr) return false;
            if (*headLines != fs_.readFileAt(files[i])) return false;
        }
        for (std::size_t i = 0; i < repo.head().size(); ++i) {
            std::vector<std::string> absPath = repo.rootPath();
            for (std::size_t j = 0; j < repo.head()[i].path().size(); ++j) {
                absPath.push_back(repo.head()[i].path()[j]);
            }
            if (!fs_.fileExists(absPath)) return false;
        }
        return true;
    }
    static std::string currentTime() {
        std::time_t now = std::time(nullptr);
        std::tm* parts = std::localtime(&now);
        char buffer[32];
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", parts);
        return std::string(buffer);
    }
    static std::vector<std::string> relativePath(const std::vector<std::string>& root,
        const std::vector<std::string>& path) {
        std::vector<std::string> rel;
        for (std::size_t i = root.size(); i < path.size(); ++i) rel.push_back(path[i]);
        return rel;
    }
    // Index of the repository that contains the current directory, or -1.
    // Index of the closest repository that contains the current directory, or -1.
    int currentRepositoryIndex() const {
        const std::vector<std::string>& path = fs_.currentDirectoryPath();
        int best = -1;
        std::size_t bestLength = 0;
        for (std::size_t i = 0; i < repositories_.size(); ++i) {
            if (!isPrefix(repositories_[i].rootPath(), path)) continue;
            if (best < 0 || repositories_[i].rootPath().size() > bestLength) {
                best = static_cast<int>(i);
                bestLength = repositories_[i].rootPath().size();
            }
        }
        return best;
    }

    static bool isPrefix(const std::vector<std::string>& prefix,
                         const std::vector<std::string>& path) {
        if (prefix.size() > path.size()) return false;
        for (std::size_t i = 0; i < prefix.size(); ++i) {
            if (prefix[i] != path[i]) return false;
        }
        return true;
    }
    VirtualFileSystem fs_;
    GitConfig config_;
    std::vector<GitRepository> repositories_;
};

} // namespace

int main() {
    Shell shell;
    shell.run();
    return 0;
}