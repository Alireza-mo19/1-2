#include "Shell.h"

#include <ctime>
#include <iostream>

#include "CommandError.h"
#include "CommandLine.h"

// The main loop: print the prompt, read one line, run it, and never exit on a command error.
void Shell::run() {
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

bool Shell::execute(const std::string& line) {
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

void Shell::requireArgCount(const std::string& command,
                            const std::vector<std::string>& args,
                            std::size_t expected) {
    if (args.size() == expected) return;
    std::string message = command + " expects " + std::to_string(expected) + " argument";
    if (expected != 1) message += "s";
    throw CommandError(message);
}

bool Shell::executeGit(const std::vector<std::string>& args) {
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

void Shell::stageFile(GitRepository& repo, const std::string& name) {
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

void Shell::stageAll(GitRepository& repo) {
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

void Shell::unstageFile(GitRepository& repo, const std::string& name) {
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

void Shell::commitChanges(GitRepository& repo, const std::string& message) {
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
bool Shell::workingTreeIsClean(GitRepository& repo) {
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

void Shell::printLog(GitRepository& repo) {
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

void Shell::printStatus(GitRepository& repo) {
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

std::string Shell::joinPath(const std::vector<std::string>& parts) {
    std::string text;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) text += "/";
        text += parts[i];
    }
    return text;
}

void Shell::sortStatusItems(std::vector<StatusItem>& items) {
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

void Shell::printSection(const std::string& title, const std::vector<StatusItem>& items,
                         bool showChange) {
    if (items.empty()) return;
    std::cout << std::endl << title << std::endl;
    for (std::size_t i = 0; i < items.size(); ++i) {
        std::cout << "    ";
        if (showChange) std::cout << items[i].change << ": ";
        std::cout << items[i].path << std::endl;
    }
}

std::string Shell::currentTime() {
    std::time_t now = std::time(nullptr);
    std::tm* parts = std::localtime(&now);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", parts);
    return std::string(buffer);
}

std::vector<std::string> Shell::relativePath(const std::vector<std::string>& root,
                                             const std::vector<std::string>& path) {
    std::vector<std::string> rel;
    for (std::size_t i = root.size(); i < path.size(); ++i) rel.push_back(path[i]);
    return rel;
}

// Index of the closest repository that contains the current directory, or -1.
int Shell::currentRepositoryIndex() const {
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

bool Shell::isPrefix(const std::vector<std::string>& prefix,
                     const std::vector<std::string>& path) {
    if (prefix.size() > path.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (prefix[i] != path[i]) return false;
    }
    return true;
}
