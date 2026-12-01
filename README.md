# Git & GitHub Simulator

A C++ simulation of a version control system (similar to Git) and a repository hosting platform (similar to GitHub).

## Project Structure

This project is divided into 4 phases:

- **Phase 1:** Workspace, local Repository, Staging Area, and Commit
- **Phase 2:** Branching, Checkout, Diff, and Merge (with Conflict Resolution)
- **Phase 3:** Remote Repositories, Push/Pull/Clone, Access Management
- **Phase 4:** File Persistence and GUI (Qt)

## Phase 2 — Implemented Features

### Branch Management
- `git branch` — list all branches (with `*` marker for current branch)
- `git branch <name>` — create a new branch at HEAD
- `git branch -d <name>` — delete a branch

### Checkout
- `git checkout <branch>` — switch to a branch (updates workspace and staging)
- `git checkout <commit_id>` — detach HEAD to a specific commit
- Detects uncommitted changes and blocks checkout
- Detects untracked files that would be overwritten

### Diff
- `git diff <file>` — line-by-line comparison between working directory and staging area
- Output format: `Line N: - old + new`

### Merge
- **Already up to date** — when target is ancestor of current
- **Fast-forward** — when current is ancestor of target
- **Three-way merge** — when both branches diverged (creates a merge commit with two parents)
- **Conflict resolution:**
  - Content conflicts (`<<<<<<<`, `=======`, `>>>>>>>` markers)
  - Modify/delete conflicts
  - Merge state blocks `checkout` and `merge` until resolved
  - Commit requires all conflicts to be resolved

### Status
- `git status` — shows current branch, staged changes, modified (not staged), and untracked files
- Detects uncommitted changes (used by checkout and merge)

## Building

```bash
g++ -std=c++17 -Wall -Wextra -o phase2.exe src/main.cpp src/core/Repository.cpp