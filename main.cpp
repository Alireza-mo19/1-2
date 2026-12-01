#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <stdexcept>
#include <sstream>
#include <algorithm>
#include <ctime>

// ============================================================
//  خطاها
// ============================================================
class GitException : public std::runtime_error {
public:
    explicit GitException(const std::string& msg) : std::runtime_error(msg) {}
};

// ============================================================
//  Commit / Branch / Head / MergeState
// ============================================================
struct Commit {
    int id = 0;
    std::vector<int> parentIds;
    std::string message;
    std::string authorName;
    std::string authorEmail;
    std::string timestamp;
    std::map<std::string, std::vector<std::string>> snapshot;
};

struct Branch {
    std::string name;
    int headCommitId = 0;
};

enum class HeadMode { Attached, Detached };

struct Head {
    HeadMode mode = HeadMode::Attached;
    std::string branchName;
    int commitId = 0;
};

struct MergeState {
    bool active = false;
    std::string targetBranch;
    int targetCommitId = 0;
    int baseCommitId = 0;
    std::set<std::string> conflictedFiles;
};

// ============================================================
//  Repository
// ============================================================
class Repository {
public:
    bool isInitialized = false;
    std::map<int, Commit> commits;
    std::map<std::string, Branch> branches;
    Head head;
    int nextCommitId = 1;

    std::string userName;
    std::string userEmail;

    std::map<std::string, std::vector<std::string>> staging;
    std::map<std::string, std::vector<std::string>> working;

    MergeState mergeState;

    void init() {
        if (isInitialized) throw GitException("repository already initialized");
        isInitialized = true;
        branches["main"] = Branch{"main", 0};
        head.mode = HeadMode::Attached;
        head.branchName = "main";
        head.commitId = 0;
        std::cout << "Initialized empty Git repository\n";
    }

    int currentHeadCommitId() const {
        if (head.mode == HeadMode::Detached) return head.commitId;
        auto it = branches.find(head.branchName);
        if (it == branches.end()) return 0;
        return it->second.headCommitId;
    }

    static bool isValidBranchName(const std::string& name) {
        if (name.empty()) return false;
        bool allDigits = true;
        for (char c : name) {
            if (!std::isdigit((unsigned char)c)) { allDigits = false; break; }
        }
        return !allDigits;
    }

    bool isAncestor(int a, int b) const {
        if (a == 0 || b == 0) return false;
        std::vector<int> stack{b};
        std::set<int> seen;
        while (!stack.empty()) {
            int id = stack.back(); stack.pop_back();
            if (seen.count(id)) continue;
            seen.insert(id);
            if (id == a) return true;
            auto it = commits.find(id);
            if (it == commits.end()) continue;
            for (int p : it->second.parentIds) stack.push_back(p);
        }
        return false;
    }

    std::set<int> allAncestors(int id) const {
        std::set<int> result;
        if (id == 0) return result;
        std::vector<int> stack{id};
        while (!stack.empty()) {
            int x = stack.back(); stack.pop_back();
            if (result.count(x)) continue;
            result.insert(x);
            auto it = commits.find(x);
            if (it == commits.end()) continue;
            for (int p : it->second.parentIds) stack.push_back(p);
        }
        return result;
    }

    int findMergeBase(int a, int b) const {
        auto A = allAncestors(a);
        auto B = allAncestors(b);
        int best = 0;
        for (int x : A) if (B.count(x) && x > best) best = x;
        return best;
    }

    std::map<std::string, std::vector<std::string>> getSnapshot(int id) const {
        if (id == 0) return {};
        auto it = commits.find(id);
        if (it == commits.end()) return {};
        return it->second.snapshot;
    }

    bool hasUncommittedChanges() const {
        int cur = currentHeadCommitId();
        auto lastSnapshot = getSnapshot(cur);

        for (const auto& [path, content] : staging) {
            if (!lastSnapshot.count(path)) return true;
            if (lastSnapshot.at(path) != content) return true;
        }
        for (const auto& [path, content] : lastSnapshot) {
            if (!staging.count(path)) return true;
        }

        for (const auto& [path, content] : working) {
            if (staging.count(path) && staging.at(path) != content) return true;
        }
        for (const auto& [path, content] : staging) {
            if (!working.count(path)) return true;
        }

        for (const auto& [path, content] : working) {
            if (!staging.count(path)) return true;
        }

        return false;
    }

    // ============================================================
    //  STATUS
    // ============================================================
    void status() const {
        if (!isInitialized) throw GitException("not a git repository");

        int cur = currentHeadCommitId();
        auto lastSnapshot = getSnapshot(cur);

        // ۱. شاخه جاری
        if (head.mode == HeadMode::Detached)
            std::cout << "HEAD detached at " << head.commitId << "\n";
        else
            std::cout << "On branch " << head.branchName << "\n";

        // ۲. Staged changes
        std::map<std::string, std::string> staged;
        for (const auto& [path, content] : staging) {
            if (!lastSnapshot.count(path)) staged[path] = "new file";
            else if (lastSnapshot.at(path) != content) staged[path] = "modified";
        }
        for (const auto& [path, content] : lastSnapshot) {
            if (!staging.count(path)) staged[path] = "deleted";
        }

        // ۳. Modified (not staged)
        std::map<std::string, std::string> modified;
        for (const auto& [path, content] : working) {
            if (staging.count(path)) {
                if (staging.at(path) != content) modified[path] = "modified";
            }
        }
        for (const auto& [path, content] : staging) {
            if (!working.count(path)) modified[path] = "deleted";
        }

        // ۴. Untracked
        std::set<std::string> untracked;
        for (const auto& [path, content] : working) {
            if (!staging.count(path)) untracked.insert(path);
        }

        // چاپ
        bool anyChange = false;

        if (!staged.empty()) {
            anyChange = true;
            std::cout << "\nStaged changes:\n";
            for (const auto& [path, type] : staged)
                std::cout << "  " << type << ": " << path << "\n";
        }

        if (!modified.empty()) {
            anyChange = true;
            std::cout << "\nModified (not staged):\n";
            for (const auto& [path, type] : modified)
                std::cout << "  " << type << ": " << path << "\n";
        }

        if (!untracked.empty()) {
            anyChange = true;
            std::cout << "\nUntracked files:\n";
            for (const auto& path : untracked)
                std::cout << "  " << path << "\n";
        }

        if (!anyChange)
            std::cout << "nothing to commit, working tree clean\n";
    }

    void listBranches() const {
        if (!isInitialized) throw GitException("not a git repository");
        for (const auto& [name, br] : branches) {
            if (head.mode == HeadMode::Attached && name == head.branchName)
                std::cout << "* " << name << "\n";
            else
                std::cout << "  " << name << "\n";
        }
    }

    void createBranch(const std::string& name) {
        if (!isInitialized) throw GitException("not a git repository");
        if (!isValidBranchName(name)) throw GitException("invalid branch name");
        if (branches.count(name)) throw GitException("branch '" + name + "' already exists");
        if (currentHeadCommitId() == 0) throw GitException("cannot create branch: no commits yet");
        branches[name] = Branch{name, currentHeadCommitId()};
    }

    void deleteBranch(const std::string& name) {
        if (!isInitialized) throw GitException("not a git repository");
        if (!branches.count(name)) throw GitException("branch '" + name + "' not found");
        if (head.mode == HeadMode::Attached && name == head.branchName)
            throw GitException("cannot delete the branch you are on");
        branches.erase(name);
    }

    void addFile(const std::string& path, const std::vector<std::string>& content) {
        if (!isInitialized) throw GitException("not a git repository");
        working[path] = content;
        staging[path] = content;
        mergeState.conflictedFiles.erase(path);
    }

    void writeFile(const std::string& path, const std::vector<std::string>& content) {
        if (!isInitialized) throw GitException("not a git repository");
        working[path] = content;
    }

    void rmFile(const std::string& path) {
        if (!isInitialized) throw GitException("not a git repository");
        working.erase(path);
        staging.erase(path);
    }

    void commit(const std::string& message) {
        if (!isInitialized) throw GitException("not a git repository");
        if (head.mode == HeadMode::Detached) throw GitException("cannot commit in detached HEAD");
        if (userName.empty() || userEmail.empty()) throw GitException("please set user.name and user.email first");

        if (mergeState.active) {
            if (!mergeState.conflictedFiles.empty()) {
                std::string list;
                for (const auto& f : mergeState.conflictedFiles) {
                    if (!list.empty()) list += ", ";
                    list += f;
                }
                throw GitException("cannot commit: unresolved conflicts in " + list);
            }

            Commit c;
            c.id = nextCommitId++;
            c.parentIds = {currentHeadCommitId(), mergeState.targetCommitId};
            c.message = message;
            c.authorName = userName;
            c.authorEmail = userEmail;
            c.snapshot = staging;

            std::time_t now = std::time(nullptr);
            char buf[32];
            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
            c.timestamp = buf;

            commits[c.id] = c;
            branches[head.branchName].headCommitId = c.id;
            head.commitId = c.id;

            mergeState = MergeState{};
            std::cout << "[" << head.branchName << " " << c.id << "] " << c.message << "\n";
            return;
        }

        if (staging.empty()) throw GitException("nothing to commit");

        Commit c;
        c.id = nextCommitId++;
        c.message = message;
        c.authorName = userName;
        c.authorEmail = userEmail;
        c.snapshot = staging;

        int parent = currentHeadCommitId();
        if (parent != 0) c.parentIds.push_back(parent);

        std::time_t now = std::time(nullptr);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        c.timestamp = buf;

        commits[c.id] = c;
        branches[head.branchName].headCommitId = c.id;

        std::cout << "[" << head.branchName << " " << c.id << "] " << c.message << "\n";
    }

    void log() const {
        if (!isInitialized) throw GitException("not a git repository");
        int cur = currentHeadCommitId();
        if (cur == 0) throw GitException("no commits yet");

        std::vector<int> stack{cur};
        std::vector<int> order;
        std::map<int, bool> seen;
        while (!stack.empty()) {
            int id = stack.back(); stack.pop_back();
            if (seen[id] || !commits.count(id)) continue;
            seen[id] = true;
            order.push_back(id);
            for (int p : commits.at(id).parentIds) stack.push_back(p);
        }
        std::sort(order.begin(), order.end(), std::greater<int>());

        for (size_t i = 0; i < order.size(); ++i) {
            const Commit& c = commits.at(order[i]);
            if (i > 0) std::cout << "\n";
            std::cout << "commit " << c.id << "\n";
            std::cout << "Author: " << c.authorName << " <" << c.authorEmail << ">\n";
            std::cout << "Date: " << c.timestamp << "\n";
            std::cout << "\n" << c.message << "\n";
        }
    }

    void checkoutBranch(const std::string& name) {
        if (!isInitialized) throw GitException("not a git repository");
        if (mergeState.active) throw GitException("cannot checkout: merge in progress");
        if (!branches.count(name)) throw GitException("branch '" + name + "' not found");
        if (head.mode == HeadMode::Attached && head.branchName == name) {
            std::cout << "'" << name << "'\n";
            return;
        }

        if (hasUncommittedChanges())
            throw GitException("cannot checkout: you have uncommitted changes. commit or discard them first");

        int targetCommit = branches[name].headCommitId;
        std::map<std::string, std::vector<std::string>> targetSnapshot;
        if (targetCommit != 0 && commits.count(targetCommit))
            targetSnapshot = commits.at(targetCommit).snapshot;

        for (const auto& [path, content] : working) {
            if (!staging.count(path) && targetSnapshot.count(path)) {
                throw GitException("untracked file '" + path + "' would be overwritten by checkout");
            }
        }

        staging = targetSnapshot;
        working = targetSnapshot;

        head.mode = HeadMode::Attached;
        head.branchName = name;
        head.commitId = targetCommit;

        std::cout << "Switched to branch '" << name << "'\n";
    }

    void checkoutCommit(int commitId) {
        if (!isInitialized) throw GitException("not a git repository");
        if (mergeState.active) throw GitException("cannot checkout: merge in progress");
        if (!commits.count(commitId)) throw GitException("commit " + std::to_string(commitId) + " not found");

        if (hasUncommittedChanges())
            throw GitException("cannot checkout: you have uncommitted changes. commit or discard them first");

        auto targetSnapshot = commits.at(commitId).snapshot;

        for (const auto& [path, content] : working) {
            if (!staging.count(path) && targetSnapshot.count(path)) {
                throw GitException("untracked file '" + path + "' would be overwritten by checkout");
            }
        }

        staging = targetSnapshot;
        working = targetSnapshot;

        head.mode = HeadMode::Detached;
        head.commitId = commitId;

        std::cout << "Note: switching to '" << commitId << "'.\n";
        std::cout << "You are in 'detached HEAD' state.\n";
    }

    void diffFile(const std::string& path) {
        if (!isInitialized) throw GitException("not a git repository");
        if (!staging.count(path)) throw GitException("file '" + path + "' is not tracked");
        if (!working.count(path)) throw GitException("file '" + path + "' does not exist in working directory");

        const auto& oldLines = staging.at(path);
        const auto& newLines = working.at(path);

        size_t maxLen = std::max(oldLines.size(), newLines.size());
        for (size_t i = 0; i < maxLen; ++i) {
            bool hasOld = i < oldLines.size();
            bool hasNew = i < newLines.size();
            if (hasOld && hasNew) {
                if (oldLines[i] != newLines[i]) {
                    std::cout << "Line " << (i + 1) << ":\n";
                    std::cout << "- " << oldLines[i] << "\n";
                    std::cout << "+ " << newLines[i] << "\n";
                }
            } else if (hasOld) {
                std::cout << "Line " << (i + 1) << ":\n";
                std::cout << "- " << oldLines[i] << "\n";
            } else {
                std::cout << "Line " << (i + 1) << ":\n";
                std::cout << "+ " << newLines[i] << "\n";
            }
        }
    }

    void merge(const std::string& targetBranch) {
        if (!isInitialized) throw GitException("not a git repository");
        if (mergeState.active) throw GitException("cannot merge: merge already in progress");
        if (head.mode == HeadMode::Detached) throw GitException("cannot merge in detached HEAD");
        if (!branches.count(targetBranch))
            throw GitException("branch '" + targetBranch + "' not found");

        if (hasUncommittedChanges())
            throw GitException("cannot merge: you have uncommitted changes. commit or discard them first");

        int curId = currentHeadCommitId();
        int tgtId = branches[targetBranch].headCommitId;

        if (tgtId == 0 || tgtId == curId || isAncestor(tgtId, curId)) {
            std::cout << "Already up to date\n";
            return;
        }

        if (curId == 0 || isAncestor(curId, tgtId)) {
            branches[head.branchName].headCommitId = tgtId;
            head.commitId = tgtId;
            staging = commits.at(tgtId).snapshot;
            working = commits.at(tgtId).snapshot;
            std::cout << "Fast-forward\n";
            return;
        }

        int base = findMergeBase(curId, tgtId);
        auto baseSnap = getSnapshot(base);
        auto curSnap  = getSnapshot(curId);
        auto tgtSnap  = getSnapshot(tgtId);

        std::set<std::string> allPaths;
        for (auto& [p, v] : baseSnap) allPaths.insert(p);
        for (auto& [p, v] : curSnap)  allPaths.insert(p);
        for (auto& [p, v] : tgtSnap)  allPaths.insert(p);

        std::map<std::string, std::vector<std::string>> merged;
        std::set<std::string> conflicts;

        for (const auto& path : allPaths) {
            bool inBase = baseSnap.count(path);
            bool inCur  = curSnap.count(path);
            bool inTgt  = tgtSnap.count(path);

            auto baseV = inBase ? baseSnap.at(path) : std::vector<std::string>{};
            auto curV  = inCur  ? curSnap.at(path)  : std::vector<std::string>{};
            auto tgtV  = inTgt  ? tgtSnap.at(path)  : std::vector<std::string>{};

            bool curChanged = (inCur != inBase) || (curV != baseV);
            bool tgtChanged = (inTgt != inBase) || (tgtV != baseV);

            if (curChanged && tgtChanged && (!inCur || !inTgt)) {
                if (!inCur && inTgt) {
                    std::cout << "CONFLICT (modify/delete): " << path << "\n";
                    merged[path] = tgtV;
                    conflicts.insert(path);
                } else if (inCur && !inTgt) {
                    std::cout << "CONFLICT (modify/delete): " << path << "\n";
                    merged[path] = curV;
                    conflicts.insert(path);
                }
                continue;
            }

            if (!curChanged && !tgtChanged) {
                if (inBase) merged[path] = baseV;
            } else if (curChanged && !tgtChanged) {
                if (inCur) merged[path] = curV;
            } else if (!curChanged && tgtChanged) {
                if (inTgt) merged[path] = tgtV;
            } else {
                size_t maxLen = std::max({baseV.size(), curV.size(), tgtV.size()});
                std::vector<std::string> result;
                bool fileConflict = false;
                for (size_t i = 0; i < maxLen; ++i) {
                    bool hb = i < baseV.size();
                    bool hc = i < curV.size();
                    bool ht = i < tgtV.size();
                    std::string b = hb ? baseV[i] : "";
                    std::string c = hc ? curV[i] : "";
                    std::string t = ht ? tgtV[i] : "";

                    bool cChanged = (hc != hb) || (c != b);
                    bool tChanged = (ht != hb) || (t != b);

                    if (!cChanged && !tChanged) {
                        if (hb) result.push_back(b);
                    } else if (cChanged && !tChanged) {
                        if (hc) result.push_back(c);
                    } else if (!cChanged && tChanged) {
                        if (ht) result.push_back(t);
                    } else {
                        if (c == t) {
                            result.push_back(c);
                        } else {
                            fileConflict = true;
                            result.push_back("<<<<<<< HEAD");
                            if (hc) result.push_back(c);
                            result.push_back("=======");
                            if (ht) result.push_back(t);
                            result.push_back(">>>>>>> " + targetBranch);
                        }
                    }
                }
                merged[path] = result;
                if (fileConflict) {
                    std::cout << "CONFLICT (content): Merge conflict in " << path << "\n";
                    conflicts.insert(path);
                }
            }
        }

        if (!conflicts.empty()) {
            mergeState.active = true;
            mergeState.targetBranch = targetBranch;
            mergeState.targetCommitId = tgtId;
            mergeState.baseCommitId = base;
            mergeState.conflictedFiles = conflicts;

            staging.clear();
            working = merged;
            for (const auto& [p, v] : merged) {
                if (!conflicts.count(p)) staging[p] = v;
            }

            std::cout << "Automatic merge failed; fix conflicts and then commit the result.\n";
            return;
        }

        Commit c;
        c.id = nextCommitId++;
        c.parentIds = {curId, tgtId};
        c.message = "Merge branch '" + targetBranch + "' into " + head.branchName;
        c.authorName = userName;
        c.authorEmail = userEmail;
        c.snapshot = merged;

        std::time_t now = std::time(nullptr);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        c.timestamp = buf;

        commits[c.id] = c;
        branches[head.branchName].headCommitId = c.id;
        head.commitId = c.id;
        staging = merged;
        working = merged;

        std::cout << "Merge made by the 'recursive' strategy.\n";
    }
};

// ============================================================
//  tokenizer
// ============================================================
static std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);
    return tokens;
}

// ============================================================
//  main
// ============================================================
int main() {
    Repository repo;
    std::string line;

    while (true) {
        std::cout << "$ ";
        if (!std::getline(std::cin, line)) break;
        if (line == "exit") break;
        if (line.empty()) continue;

        try {
            auto t = tokenize(line);
            if (t.empty()) continue;

            if (t[0] == "git" && t.size() >= 2 && t[1] == "config") {
                if (t.size() < 4) throw GitException("usage: git config user.name|user.email <value>");
                std::string value;
                for (size_t i = 3; i < t.size(); ++i) {
                    if (i > 3) value += " ";
                    value += t[i];
                }
                if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                    value = value.substr(1, value.size() - 2);
                if (t[2] == "user.name")  repo.userName = value;
                else if (t[2] == "user.email") repo.userEmail = value;
                else throw GitException("unknown config key: " + t[2]);
            }
            else if (t[0] == "git" && t.size() == 2 && t[1] == "init") {
                repo.init();
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "branch") {
                if (t.size() == 2) repo.listBranches();
                else if (t.size() == 3 && t[2] != "-d") repo.createBranch(t[2]);
                else if (t.size() == 4 && t[2] == "-d") repo.deleteBranch(t[3]);
                else throw GitException("usage: git branch [-d <name>] | <name>");
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "add") {
                if (t.size() < 3) throw GitException("usage: git add <file> [--content \"...|...\"]");
                std::string path = t[2];
                std::vector<std::string> content;
                if (t.size() >= 5 && t[3] == "--content") {
                    std::string joined;
                    for (size_t i = 4; i < t.size(); ++i) {
                        if (i > 4) joined += " ";
                        joined += t[i];
                    }
                    if (joined.size() >= 2 && joined.front() == '"' && joined.back() == '"')
                        joined = joined.substr(1, joined.size() - 2);
                    std::stringstream ss(joined);
                    std::string seg;
                    while (std::getline(ss, seg, '|')) content.push_back(seg);
                }
                repo.addFile(path, content);
            }
            else if (t[0] == "write" && t.size() >= 4 && t[2] == "--content") {
                std::string path = t[1];
                std::string joined;
                for (size_t i = 3; i < t.size(); ++i) {
                    if (i > 3) joined += " ";
                    joined += t[i];
                }
                if (joined.size() >= 2 && joined.front() == '"' && joined.back() == '"')
                    joined = joined.substr(1, joined.size() - 2);
                std::vector<std::string> content;
                std::stringstream ss(joined);
                std::string seg;
                while (std::getline(ss, seg, '|')) content.push_back(seg);
                repo.writeFile(path, content);
            }
            else if (t[0] == "rm" && t.size() == 2) {
                repo.rmFile(t[1]);
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "commit") {
                if (t.size() < 4 || t[2] != "-m") throw GitException("usage: git commit -m \"<message>\"");
                std::string msg;
                for (size_t i = 3; i < t.size(); ++i) {
                    if (i > 3) msg += " ";
                    msg += t[i];
                }
                if (msg.size() >= 2 && msg.front() == '"' && msg.back() == '"')
                    msg = msg.substr(1, msg.size() - 2);
                repo.commit(msg);
            }
            else if (t[0] == "git" && t.size() == 2 && t[1] == "log") {
                repo.log();
            }
            else if (t[0] == "git" && t.size() == 2 && t[1] == "status") {
                repo.status();
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "checkout") {
                if (t.size() != 3) throw GitException("usage: git checkout <branch|commit_id>");
                std::string target = t[2];
                bool isNum = !target.empty();
                for (char c : target) if (!std::isdigit((unsigned char)c)) { isNum = false; break; }
                if (isNum) repo.checkoutCommit(std::stoi(target));
                else repo.checkoutBranch(target);
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "diff") {
                if (t.size() != 3) throw GitException("usage: git diff <file>");
                repo.diffFile(t[2]);
            }
            else if (t[0] == "git" && t.size() >= 2 && t[1] == "merge") {
                if (t.size() != 3) throw GitException("usage: git merge <branch>");
                repo.merge(t[2]);
            }
            else {
                throw GitException("unknown command: " + line);
            }
        } catch (const GitException& e) {
            std::cout << "Error: " << e.what() << "\n";
        } catch (const std::exception& e) {
            std::cout << "Error: " << e.what() << "\n";
        }
    }
    return 0;
}