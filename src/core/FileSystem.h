#pragma once

#include <string>
#include <vector>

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

    Directory* findDirectory(const std::string& name);
    File* findFile(const std::string& name);
    bool contains(const std::string& name);
    Directory* addDirectory(const std::string& name);
    File* addFile(const std::string& name);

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
    std::string currentPath() const;
    const std::vector<std::string>& currentDirectoryPath() const { return cwd_; }

    void makeDirectory(const std::string& name);
    void changeDirectory(const std::string& path);
    std::vector<std::string> listNames();

    void createFile(const std::string& name);
    void writeFile(const std::string& name, const std::string& text);
    void appendFile(const std::string& name, const std::string& text);
    std::vector<std::string> readFile(const std::string& name);
    void removeFile(const std::string& name);

    bool fileExists(const std::vector<std::string>& path);
    bool directoryExists(const std::vector<std::string>& path);
    std::vector<std::string> readFileAt(const std::vector<std::string>& path);
    void collectFiles(const std::vector<std::string>& dirPath,
                      std::vector<std::vector<std::string> >& out);

private:
    Directory* currentDirectory();
    Directory* directoryAt(const std::vector<std::string>& path);
    static bool isValidName(const std::string& name);
    static std::vector<std::string> splitPath(const std::string& path);
    static void sortNames(std::vector<std::string>& names);
    static std::vector<std::string> parentOf(const std::vector<std::string>& path);

    Directory root_;
    std::vector<std::string> cwd_;  // empty means the root directory
};
