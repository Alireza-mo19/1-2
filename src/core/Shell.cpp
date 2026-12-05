#include "Shell.h"
#include <ctime>
#include <iostream>
#include <cstdlib>

#include "CommandError.h"
#include "CommandLine.h"

void Shell::run() {
    std::string line;
    bool running = true;
    while (running) {
        std::cout << "$ " << std::flush;
        if (!std::getline(std::cin, line)) break;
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

    if (command == "exit") { requireArgCount(command, args, 0); return false; }
    if (command == "pwd") { requireArgCount(command, args, 0); std::cout << fs_.currentPath() << std::endl; return true; }
    if (command == "mkdir") { requireArgCount(command, args, 1); fs_.makeDirectory(args[0]); return true; }
    if (command == "cd") { requireArgCount(command, args, 1); fs_.changeDirectory(args[0]); return true; }
    if (command == "ls") {
        requireArgCount(command, args, 0);
        std::vector<std::string> names = fs_.listNames();
        for (std::size_t i = 0; i < names.size(); ++i) std::cout << names[i] << std::endl;
        return true;
    }
    if (command == "touch") { requireArgCount(command, args, 1); fs_.createFile(args[0]); return true; }
    if (command == "echo") {
        if (args.size() != 3 || (args[1] != ">" && args[1] != ">>")) throw CommandError("echo: usage: echo \"TEXT\" > FILE");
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
    if (command == "rm") { requireArgCount(command, args, 1); fs_.removeFile(args[0]); return true; }
    if (command == "git") return executeGit(args);

    throw CommandError("command not found: " + command);
}

void Shell::requireArgCount(const std::string& command, const std::vector<std::string>& args, std::size_t expected) {
    if (args.size() == expected) return;
    std::string message = command + " expects " + std::to_string(expected) + " argument";
    if (expected != 1) message += "s";
    throw CommandError(message);
}

bool Shell::executeGit(const std::vector<std::string>& args) {
    if (args.empty()) throw CommandError("git: missing subcommand");
    const std::string& sub = args[0];

    if (sub == "config") {
        if (args.size() != 3) throw CommandError("git config: usage: git config <user.name|user.email> \"<VALUE>\"");
        if (args[1] == "user.name") config_.setName(args[2]);
        else if (args[1] == "user.email") config_.setEmail(args[2]);
        else throw CommandError("git config: unsupported key");
        return true;
    }
    if (sub == "init") {
        if (args.size() != 1) throw CommandError("git init: takes no arguments");
        if (currentRepositoryIndex() >= 0) throw CommandError("git init: repository already exists");
        repositories_.push_back(GitRepository(fs_.currentDirectoryPath()));
        std::cout << "Initialized empty Git repository in " << fs_.currentPath() << std::endl;
        return true;
    }

    int repoIndex = currentRepositoryIndex();
    if (repoIndex < 0) throw CommandError("git " + sub + ": not a git repository");
    GitRepository& repo = repositories_[repoIndex];

    if (sub == "add") {
        if (args.size() != 2) throw CommandError("git add: usage: git add <FILE> | git add .");
        if (args[1] == ".") stageAll(repo);
        else stageFile(repo, args[1]);
        return true;
    }
    if (sub == "reset") {
        if (args.size() != 2) throw CommandError("git reset: usage: git reset <FILE>");
        unstageFile(repo, args[1]);
        return true;
    }
    if (sub == "log") { if (args.size() != 1) throw CommandError("git log: takes no arguments"); printLog(repo); return true; }
    if (sub == "status") { if (args.size() != 1) throw CommandError("git status: takes no arguments"); printStatus(repo); return true; }
    if (sub == "commit") {
        if (args.size() != 3 || args[1] != "-m") throw CommandError("git commit: usage: git commit -m \"<MESSAGE>\"");
        commitChanges(repo, args[2]);
        return true;
    }
    if (sub == "branch") { branchCommand(repo, args); return true; }
    if (sub == "checkout") { checkoutCommand(repo, args); return true; }
    if (sub == "diff") { diffCommand(repo, args); return true; }
    if (sub == "merge") { mergeCommand(repo, args); return true; }

    throw CommandError("git: unknown command: " + sub);
}

void Shell::stageFile(GitRepository& repo, const std::string& name) {
    std::vector<std::string> absPath = fs_.currentDirectoryPath();
    absPath.push_back(name);
    std::vector<std::string> relPath = relativePath(repo.rootPath(), absPath);

    if (fs_.fileExists(absPath)) { repo.index().set(relPath, fs_.readFileAt(absPath)); return; }
    if (fs_.directoryExists(absPath)) throw CommandError("git add: '" + name + "' is a directory");
    if (repo.index().has(relPath)) { repo.index().remove(relPath); return; }
    throw CommandError("git add: pathspec did not match any files: " + name);
}

void Shell::stageAll(GitRepository& repo) {
    std::vector<std::string> cwd = fs_.currentDirectoryPath();
    std::vector<std::vector<std::string> > files;
    fs_.collectFiles(cwd, files);
    for (std::size_t i = 0; i < files.size(); ++i) {
        repo.index().set(relativePath(repo.rootPath(), files[i]), fs_.readFileAt(files[i]));
    }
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
    if (repo.headHas(relPath)) { repo.index().set(relPath, *repo.headFile(relPath)); return; }
    if (repo.index().has(relPath)) { repo.index().remove(relPath); return; }
    throw CommandError("git reset: '" + name + "' does not match any tracked file");
}

void Shell::commitChanges(GitRepository& repo, const std::string& message) {
    if (!config_.hasName() || !config_.hasEmail()) throw CommandError("git commit: user identity is not set");
    
    if (repo.isMerging()) {
        int id = repo.lastCommitId() + 1;
        std::vector<int> parents;
        parents.push_back(repo.currentHeadCommitId());
        parents.push_back(repo.mergeTargetId());
        Commit commit(id, parents, message, config_.name(), config_.email(), currentTime(), repo.index().entries());
        repo.addCommit(commit);
        repo.setMerging(false);
        std::cout << "[" << repo.currentBranchName() << " " << id << "] " << message << std::endl;
        return;
    }

    if (repo.indexMatchesHead()) {
        if (workingTreeIsClean(repo)) std::cout << "nothing to commit, working tree clean" << std::endl;
        else std::cout << "no changes added to commit" << std::endl;
        return;
    }

    int id = repo.lastCommitId() + 1;
    std::vector<int> parents;
    if (repo.currentHeadCommitId() != 0) parents.push_back(repo.currentHeadCommitId());
    
    Commit commit(id, parents, message, config_.name(), config_.email(), currentTime(), repo.index().entries());
    repo.addCommit(commit);
    std::cout << "[" << repo.currentBranchName() << " " << id << "] " << message << std::endl;
}

bool Shell::workingTreeIsClean(GitRepository& repo) {
    std::vector<std::vector<std::string> > files;
    fs_.collectFiles(repo.rootPath(), files);
    std::vector<FileSnapshot> headSnap = repo.head();
    
    for (std::size_t i = 0; i < files.size(); ++i) {
        std::vector<std::string> rel = relativePath(repo.rootPath(), files[i]);
        bool found = false;
        for (std::size_t j = 0; j < headSnap.size(); ++j) {
            if (headSnap[j].path() == rel) {
                if (headSnap[j].lines() == fs_.readFileAt(files[i])) found = true;
                break;
            }
        }
        if (!found) return false;
    }
    
    for (std::size_t i = 0; i < headSnap.size(); ++i) {
        std::vector<std::string> absPath = repo.rootPath();
        for (std::size_t j = 0; j < headSnap[i].path().size(); ++j) absPath.push_back(headSnap[i].path()[j]);
        if (!fs_.fileExists(absPath)) return false;
    }
    return true;
}

void Shell::printLog(GitRepository& repo) {
    if (repo.commits().empty()) throw CommandError("git log: no commits yet");
    
    std::vector<int> stack;
    stack.push_back(repo.currentHeadCommitId());
    std::vector<int> reachable;
    
    while (!stack.empty()) {
        int id = stack.back(); stack.pop_back();
        bool seen = false;
        for (std::size_t i = 0; i < reachable.size(); ++i) if (reachable[i] == id) seen = true;
        if (seen || id == 0) continue;
        reachable.push_back(id);
        const Commit* c = repo.findCommit(id);
        if (c) for (std::size_t i = 0; i < c->parentIds().size(); ++i) stack.push_back(c->parentIds()[i]);
    }
    
    for (std::size_t i = 0; i + 1 < reachable.size(); ++i) {
        for (std::size_t j = i + 1; j < reachable.size(); ++j) {
            if (reachable[j] > reachable[i]) { int temp = reachable[i]; reachable[i] = reachable[j]; reachable[j] = temp; }
        }
    }

    for (std::size_t i = 0; i < reachable.size(); ++i) {
        const Commit* commit = repo.findCommit(reachable[i]);
        if (!commit) continue;
        if (i > 0) std::cout << std::endl;
        std::cout << "commit " << commit->id() << std::endl;
        std::cout << "Author: " << commit->authorName() << " <" << commit->authorEmail() << ">" << std::endl;
        std::cout << "Date: " << commit->date() << std::endl;
        std::cout << std::endl;
        std::cout << "    " << commit->message() << std::endl;
    }
}

void Shell::printStatus(GitRepository& repo) {
    if (repo.isMerging()) std::cout << "You have unmerged paths. (fix conflicts and run \"git commit\")" << std::endl;
    if (repo.isDetached()) std::cout << "HEAD detached at " << repo.detachedCommitId() << std::endl;
    else std::cout << "On branch " << repo.currentBranchName() << std::endl;

    std::vector<StatusItem> staged, modified, untracked;
    std::vector<FileSnapshot> headSnap = repo.head();

    for (std::size_t i = 0; i < repo.index().entries().size(); ++i) {
        const FileSnapshot& entry = repo.index().entries()[i];
        StatusItem item; item.path = joinPath(entry.path());
        bool found = false;
        for (std::size_t j = 0; j < headSnap.size(); ++j) {
            if (headSnap[j].path() == entry.path()) {
                if (headSnap[j].lines() != entry.lines()) item.change = "modified";
                found = true; break;
            }
        }
        if (!found) item.change = "new file";
        if (!item.change.empty()) staged.push_back(item);
    }
    for (std::size_t i = 0; i < headSnap.size(); ++i) {
        if (!repo.index().has(headSnap[i].path())) {
            StatusItem item; item.path = joinPath(headSnap[i].path()); item.change = "deleted";
            staged.push_back(item);
        }
    }
    sortStatusItems(staged);
    printSection("Staged changes:", staged, true);

    for (std::size_t i = 0; i < repo.index().entries().size(); ++i) {
        const FileSnapshot& entry = repo.index().entries()[i];
        std::vector<std::string> absPath = repo.rootPath();
        for (std::size_t j = 0; j < entry.path().size(); ++j) absPath.push_back(entry.path()[j]);
        
        StatusItem item; item.path = joinPath(entry.path());
        if (!fs_.fileExists(absPath)) item.change = "deleted";
        else if (fs_.readFileAt(absPath) != entry.lines()) item.change = "modified";
        if (!item.change.empty()) modified.push_back(item);
    }
    sortStatusItems(modified);
    printSection("Modified (not staged):", modified, true);

    std::vector<std::vector<std::string> > files;
    fs_.collectFiles(repo.rootPath(), files);
    for (std::size_t i = 0; i < files.size(); ++i) {
        std::vector<std::string> relPath = relativePath(repo.rootPath(), files[i]);
        if (!repo.index().has(relPath)) {
            StatusItem item; item.path = joinPath(relPath);
            untracked.push_back(item);
        }
    }
    sortStatusItems(untracked);
    printSection("Untracked files:", untracked, false);

    if (staged.empty() && modified.empty() && untracked.empty() && !repo.isMerging()) {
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
        for (std::size_t j = i + 1; j < items.size(); ++j) if (items[j].path < items[smallest].path) smallest = j;
        if (smallest != i) { StatusItem temp = items[i]; items[i] = items[smallest]; items[smallest] = temp; }
    }
}

void Shell::printSection(const std::string& title, const std::vector<StatusItem>& items, bool showChange) {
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

std::vector<std::string> Shell::relativePath(const std::vector<std::string>& root, const std::vector<std::string>& path) {
    std::vector<std::string> rel;
    for (std::size_t i = root.size(); i < path.size(); ++i) rel.push_back(path[i]);
    return rel;
}

int Shell::currentRepositoryIndex() const {
    const std::vector<std::string>& path = fs_.currentDirectoryPath();
    int best = -1;
    std::size_t bestLength = 0;
    for (std::size_t i = 0; i < repositories_.size(); ++i) {
        if (!isPrefix(repositories_[i].rootPath(), path)) continue;
        if (best < 0 || repositories_[i].rootPath().size() > bestLength) {
            best = static_cast<int>(i); bestLength = repositories_[i].rootPath().size();
        }
    }
    return best;
}

bool Shell::isPrefix(const std::vector<std::string>& prefix, const std::vector<std::string>& path) {
    if (prefix.size() > path.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i) if (prefix[i] != path[i]) return false;
    return true;
}

// ============================================================
// Phase 2 Implementations
// ============================================================

bool Shell::hasUncommittedChanges(GitRepository& repo) {
    if (!repo.indexMatchesHead()) return true;   // staged changes
    for (std::size_t i = 0; i < repo.index().entries().size(); ++i) {
        const FileSnapshot& entry = repo.index().entries()[i];
        std::vector<std::string> absPath = repo.rootPath();
        for (std::size_t j = 0; j < entry.path().size(); ++j) absPath.push_back(entry.path()[j]);
        if (!fs_.fileExists(absPath)) return true;                       // tracked file deleted
        if (fs_.readFileAt(absPath) != entry.lines()) return true;       // tracked file modified
    }
    // Untracked files are ignored on purpose: they do not block a checkout.
    return false;
}

void Shell::checkUntrackedCollisions(GitRepository& repo, const std::vector<FileSnapshot>& snapshot) {
    std::vector<std::vector<std::string> > files;
    fs_.collectFiles(repo.rootPath(), files);
    for (std::size_t i = 0; i < files.size(); ++i) {
        std::vector<std::string> rel = relativePath(repo.rootPath(), files[i]);
        if (repo.index().has(rel)) continue;   // tracked files are replaced by the target snapshot
        for (std::size_t j = 0; j < snapshot.size(); ++j) {
            if (snapshot[j].path() == rel) {
                throw CommandError("checkout: untracked file would be overwritten: " + joinPath(rel));
            }
        }
    }
}

void Shell::writeFileAt(const std::vector<std::string>& absPath, const std::vector<std::string>& lines) {
    if (absPath.empty()) return;
    std::vector<std::string> parent = absPath;
    parent.pop_back();
    
    std::vector<std::string> savedCwd = fs_.currentDirectoryPath();
    fs_.changeDirectory("/");
    for (std::size_t i = 0; i < parent.size(); ++i) fs_.changeDirectory(parent[i]);
    
    std::string name = absPath.back();
    if (fs_.fileExists(absPath)) fs_.removeFile(name);
    
    fs_.createFile(name);
    if (!lines.empty()) {
        fs_.writeFile(name, lines[0]);
        for (std::size_t i = 1; i < lines.size(); ++i) fs_.appendFile(name, lines[i]);
    }
    
    fs_.changeDirectory("/");
    for (std::size_t i = 0; i < savedCwd.size(); ++i) fs_.changeDirectory(savedCwd[i]);
}

void Shell::restoreWorkspace(GitRepository& repo, const std::vector<FileSnapshot>& snapshot) {
    std::vector<std::vector<std::string> > allFiles;
    fs_.collectFiles(repo.rootPath(), allFiles);
    for (std::size_t k = 0; k < allFiles.size(); ++k) {
        std::vector<std::string> absPath = allFiles[k];
        std::vector<std::string> rel = relativePath(repo.rootPath(), absPath);
        if (!repo.index().has(rel)) continue;   // keep untracked files untouched
        std::string name = absPath.back();
        std::vector<std::string> parent = absPath;
        parent.pop_back();
        std::vector<std::string> savedCwd = fs_.currentDirectoryPath();
        fs_.changeDirectory("/");
        for (std::size_t p = 0; p < parent.size(); ++p) fs_.changeDirectory(parent[p]);
        fs_.removeFile(name);
        fs_.changeDirectory("/");
        for (std::size_t p = 0; p < savedCwd.size(); ++p) fs_.changeDirectory(savedCwd[p]);
    }
    
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        std::vector<std::string> absPath = repo.rootPath();
        for (std::size_t j = 0; j < snapshot[i].path().size(); ++j) absPath.push_back(snapshot[i].path()[j]);
        writeFileAt(absPath, snapshot[i].lines());
    }
}
void checkUntrackedCollisions(GitRepository& repo, const std::vector<FileSnapshot>& snapshot);
void Shell::syncIndex(GitRepository& repo, const std::vector<FileSnapshot>& snapshot) {
    repo.index().clear();
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        repo.index().set(snapshot[i].path(), snapshot[i].lines());
    }
}
bool Shell::isValidBranchName(const std::string& name) {
    if (name.empty()) return false;
    bool allDigits = true;
    for (std::size_t i = 0; i < name.size(); ++i) {
        char c = name[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
        if (!ok) return false;
        if (c < '0' || c > '9') allDigits = false;
    }
    if (allDigits) return false;   // فقط ارقام مجاز نیست
    return true;
}
void Shell::branchCommand(GitRepository& repo, const std::vector<std::string>& args) {
    if (args.size() == 1) {
        std::vector<std::string> names;
        for (std::size_t i = 0; i < repo.branches().size(); ++i) names.push_back(repo.branches()[i].name());
        for (std::size_t i = 0; i + 1 < names.size(); ++i) {
            for (std::size_t j = i + 1; j < names.size(); ++j) {
                if (names[j] < names[i]) { std::string tmp = names[i]; names[i] = names[j]; names[j] = tmp; }
            }
        }
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (!repo.isDetached() && names[i] == repo.currentBranchName()) std::cout << "* ";
            else std::cout << "  ";
            std::cout << names[i] << std::endl;
        }
    } else if (args.size() == 2 && args[1] != "-d") {
    if (!isValidBranchName(args[1]))
        throw CommandError("git branch: invalid branch name: " + args[1]);
    if (repo.currentHeadCommitId() == 0) throw CommandError("cannot create branch: no commits yet");
    for (std::size_t i = 0; i < repo.branches().size(); ++i) {
        if (repo.branches()[i].name() == args[1]) throw CommandError("branch already exists");
    }
    repo.branches().push_back(Branch(args[1], repo.currentHeadCommitId()));
    }
     else if (args.size() == 3 && args[1] == "-d") {
        bool found = false;
        for (std::size_t i = 0; i < repo.branches().size(); ++i) {
            if (repo.branches()[i].name() == args[2]) {
                if (!repo.isDetached() && repo.branches()[i].name() == repo.currentBranchName()) throw CommandError("cannot delete the branch you are on");
                repo.branches().erase(repo.branches().begin() + i);
                if (repo.currentBranchIndex() > (int)i) repo.setCurrentBranchIndex(repo.currentBranchIndex() - 1);
                found = true; break;
            }
        }
        if (!found) throw CommandError("branch not found");
    } else {
        throw CommandError("git branch: invalid arguments");
    }
}

void Shell::checkoutCommand(GitRepository& repo, const std::vector<std::string>& args) {
    if (args.size() != 2) throw CommandError("git checkout: usage: git checkout <BRANCH|COMMIT_ID>");
    if (repo.isMerging()) throw CommandError("cannot checkout: merge in progress");
    if (hasUncommittedChanges(repo)) throw CommandError("cannot checkout: you have uncommitted changes");

    std::string target = args[1];
    bool isNum = !target.empty();
    for (std::size_t i = 0; i < target.size(); ++i) if (!isdigit(target[i])) { isNum = false; break; }

    if (isNum) {
        int cid = std::stoi(target);
        const Commit* c = repo.findCommit(cid);
        if (!c) throw CommandError("commit not found");
        checkUntrackedCollisions(repo, c->files());
        repo.setDetached(true, cid);
        restoreWorkspace(repo, c->files());
        syncIndex(repo, c->files());
        std::cout << "Note: switching to '" << cid << "'.\nYou are in 'detached HEAD' state." << std::endl;
        return;
    }

    if (!isValidBranchName(target))
        throw CommandError("git checkout: invalid branch name: " + target);

    for (std::size_t i = 0; i < repo.branches().size(); ++i) {
        if (repo.branches()[i].name() == target) {
            if (!repo.isDetached() && repo.currentBranchName() == target) {
                std::cout << "Already on '" << target << "'" << std::endl;
                return;
            }
            const Commit* targetCommit = repo.findCommit(repo.branches()[i].headCommitId());
            if (targetCommit == nullptr) throw CommandError("branch has no commits");
            checkUntrackedCollisions(repo, targetCommit->files());
            repo.setCurrentBranchIndex(i);
            repo.setDetached(false);
            restoreWorkspace(repo, targetCommit->files());
            syncIndex(repo, targetCommit->files());
            std::cout << "Switched to branch '" << target << "'" << std::endl;
            return;
        }
    }
    throw CommandError("branch not found");
}
void Shell::diffCommand(GitRepository& repo, const std::vector<std::string>& args) {
    if (args.size() != 2) throw CommandError("git diff: usage: git diff <FILE_NAME>");
    std::vector<std::string> absPath = fs_.currentDirectoryPath();
    absPath.push_back(args[1]);
    std::vector<std::string> relPath = relativePath(repo.rootPath(), absPath);

    if (!repo.index().has(relPath)) throw CommandError("file is not tracked");
    if (!fs_.fileExists(absPath)) throw CommandError("file does not exist in working directory");

    std::vector<std::string> oldLines = *repo.index().find(relPath);
    std::vector<std::string> newLines = fs_.readFileAt(absPath);

    std::size_t maxLen = oldLines.size() > newLines.size() ? oldLines.size() : newLines.size();
    for (std::size_t i = 0; i < maxLen; ++i) {
        bool hasOld = i < oldLines.size();
        bool hasNew = i < newLines.size();
        if (hasOld && hasNew && oldLines[i] == newLines[i]) continue;
        
        std::cout << "Line " << (i + 1) << ":" << std::endl;
        if (hasOld) std::cout << "- " << oldLines[i] << std::endl;
        if (hasNew) std::cout << "+ " << newLines[i] << std::endl;
    }
}

void Shell::collectAncestors(GitRepository& repo, int id, std::vector<int>& out) {
    if (id == 0) return;
    for (std::size_t i = 0; i < out.size(); ++i) if (out[i] == id) return;
    out.push_back(id);
    const Commit* c = repo.findCommit(id);
    if (c) for (std::size_t i = 0; i < c->parentIds().size(); ++i) collectAncestors(repo, c->parentIds()[i], out);
}

int Shell::findMergeBase(GitRepository& repo, int a, int b) {
    std::vector<int> ancA, ancB;
    collectAncestors(repo, a, ancA);
    collectAncestors(repo, b, ancB);
    int best = 0;
    for (std::size_t i = 0; i < ancA.size(); ++i) {
        for (std::size_t j = 0; j < ancB.size(); ++j) {
            if (ancA[i] == ancB[j] && ancA[i] > best) best = ancA[i];
        }
    }
    return best;
}

void Shell::mergeCommand(GitRepository& repo, const std::vector<std::string>& args) {
    if (args.size() != 2) throw CommandError("git merge: usage: git merge <BRANCH_NAME>");
    if (repo.isMerging()) throw CommandError("cannot merge: merge already in progress");
    if (repo.isDetached()) throw CommandError("cannot merge in detached HEAD");
    
    int targetIdx = -1;
    for (std::size_t i = 0; i < repo.branches().size(); ++i) {
        if (repo.branches()[i].name() == args[1]) targetIdx = i;
    }
    if (targetIdx < 0) throw CommandError("branch not found");
    
    int curId = repo.currentHeadCommitId();
    int tgtId = repo.branches()[targetIdx].headCommitId();
    if (tgtId == 0) { std::cout << "Already up to date" << std::endl; return; }
if (curId == tgtId) { std::cout << "Already up to date" << std::endl; return; }

// 1) پیش‌شرط: تغییرات کامیت‌نشده — قبل از هر کاری
if (hasUncommittedChanges(repo))
    throw CommandError("cannot merge: you have uncommitted changes");

// 2) تشخیص ancestor بودن HEAD فعلی نسبت به شاخه هدف
std::vector<int> ancTgt;
collectAncestors(repo, tgtId, ancTgt);
bool curIsAncestor = false;
for (std::size_t i = 0; i < ancTgt.size(); ++i)
    if (ancTgt[i] == curId) { curIsAncestor = true; break; }

if (curIsAncestor) {
    repo.branches()[repo.currentBranchIndex()].setHeadCommitId(tgtId);
    std::vector<FileSnapshot> snapshot = repo.head();
    restoreWorkspace(repo, snapshot);
    syncIndex(repo, snapshot);
    std::cout << "Fast-forward" << std::endl;
    return;
}
    // if (tgtId == 0 || curId == tgtId) { std::cout << "Already up to date" << std::endl; return; }
    
    // std::vector<int> ancTgt; collectAncestors(repo, tgtId, ancTgt);
    // bool curIsAncestor = false;
    // for (std::size_t i = 0; i < ancTgt.size(); ++i) if (ancTgt[i] == curId) curIsAncestor = true;

    // if (curIsAncestor) {
    //     repo.branches()[repo.currentBranchIndex()].setHeadCommitId(tgtId);
    //     std::vector<FileSnapshot> snapshot = repo.head();
    //     restoreWorkspace(repo, snapshot);
    //     syncIndex(repo, snapshot);
    //     std::cout << "Fast-forward" << std::endl;
    //     return;
    // }

    
    int baseId = findMergeBase(repo, curId, tgtId);
    std::vector<FileSnapshot> baseSnap, curSnap, tgtSnap;
    if (baseId) { const Commit* c = repo.findCommit(baseId); if (c) baseSnap = c->files(); }
    if (curId) { const Commit* c = repo.findCommit(curId); if (c) curSnap = c->files(); }
    if (tgtId) { const Commit* c = repo.findCommit(tgtId); if (c) tgtSnap = c->files(); }
    
    std::vector<FileSnapshot> merged;
    std::vector<std::string> conflicts;

    std::vector<std::vector<std::string> > allPaths;
    for (std::size_t i = 0; i < baseSnap.size(); ++i) allPaths.push_back(baseSnap[i].path());
    for (std::size_t i = 0; i < curSnap.size(); ++i) allPaths.push_back(curSnap[i].path());
    for (std::size_t i = 0; i < tgtSnap.size(); ++i) allPaths.push_back(tgtSnap[i].path());

    for (std::size_t i = 0; i < allPaths.size(); ++i) {
        std::vector<std::string> p = allPaths[i];
        bool dup = false;
        for (std::size_t j = 0; j < i; ++j) if (allPaths[j] == p) dup = true;
        if (dup) continue;

        std::vector<std::string> baseV, curV, tgtV;
        bool inBase = false, inCur = false, inTgt = false;
        for (std::size_t j = 0; j < baseSnap.size(); ++j) if (baseSnap[j].path() == p) { baseV = baseSnap[j].lines(); inBase = true; }
        for (std::size_t j = 0; j < curSnap.size(); ++j) if (curSnap[j].path() == p) { curV = curSnap[j].lines(); inCur = true; }
        for (std::size_t j = 0; j < tgtSnap.size(); ++j) if (tgtSnap[j].path() == p) { tgtV = tgtSnap[j].lines(); inTgt = true; }

        bool curChanged = (inCur != inBase) || (curV != baseV);
        bool tgtChanged = (inTgt != inBase) || (tgtV != baseV);

        if (curChanged && tgtChanged && (!inCur || !inTgt)) {
            std::cout << "CONFLICT (modify/delete): " << joinPath(p) << std::endl;
            if (inCur) merged.push_back(FileSnapshot(p, curV));
            else merged.push_back(FileSnapshot(p, tgtV));
            conflicts.push_back(joinPath(p));
            continue;
        }

        if (!curChanged && !tgtChanged) {
            if (inBase) merged.push_back(FileSnapshot(p, baseV));
        } else if (curChanged && !tgtChanged) {
            if (inCur) merged.push_back(FileSnapshot(p, curV));
        } else if (!curChanged && tgtChanged) {
            if (inTgt) merged.push_back(FileSnapshot(p, tgtV));
        } else {
            std::vector<std::string> result;
            std::size_t maxLen = baseV.size();
            if (curV.size() > maxLen) maxLen = curV.size();
            if (tgtV.size() > maxLen) maxLen = tgtV.size();
            bool conflict = false;
            for (std::size_t k = 0; k < maxLen; ++k) {
                bool hb = k < baseV.size(), hc = k < curV.size(), ht = k < tgtV.size();
                std::string b = hb ? baseV[k] : "", c = hc ? curV[k] : "", t = ht ? tgtV[k] : "";
                bool cCh = (hc != hb) || (c != b);
                bool tCh = (ht != hb) || (t != b);

                if (!cCh && !tCh) { if (hb) result.push_back(b); }
                else if (cCh && !tCh) { if (hc) result.push_back(c); }
                else if (!cCh && tCh) { if (ht) result.push_back(t); }
                else {
                    if (c == t) result.push_back(c);
                    else {
                        conflict = true;
                        result.push_back("<<<<<<< HEAD");
                        if (hc) result.push_back(c);
                        result.push_back("=======");
                        if (ht) result.push_back(t);
                        result.push_back(">>>>>>> " + args[1]);
                    }
                }
            }
            merged.push_back(FileSnapshot(p, result));
            if (conflict) { std::cout << "CONFLICT (content): Merge conflict in " << joinPath(p) << std::endl; conflicts.push_back(joinPath(p)); }
        }
    }

  if (!conflicts.empty()) {
    std::cout << "Automatic merge failed; fix conflicts and then commit the result." << std::endl;
    restoreWorkspace(repo, merged);
    repo.setMerging(true);
    repo.setMergeTargetId(tgtId);

    // فایل‌های بدون تداخل را stage کن
    repo.index().clear();
    for (std::size_t i = 0; i < merged.size(); ++i) {
        bool isConflict = false;
        std::string p = joinPath(merged[i].path());
        for (std::size_t c = 0; c < conflicts.size(); ++c)
            if (conflicts[c] == p) { isConflict = true; break; }
        if (!isConflict) repo.index().set(merged[i].path(), merged[i].lines());
    }

    // فایل‌های conflict باید حاوی marker باشند (که merged همین‌طور است)،
    // ولی نباید در index باشند تا commit خطا بدهد.
    return;
    }

    int id = repo.lastCommitId() + 1;
    std::vector<int> parents; parents.push_back(curId); parents.push_back(tgtId);
    Commit commit(id, parents, "Merge branch '" + args[1] + "' into " + repo.currentBranchName(), config_.name(), config_.email(), currentTime(), merged);
    repo.addCommit(commit);
    restoreWorkspace(repo, merged);
    syncIndex(repo, merged);
    std::cout << "Merge made by the 'recursive' strategy." << std::endl;
}