@echo off
g++ -std=c++17 -Wall -Wextra -o gitsim.exe main.cpp src/core/FileSystem.cpp src/core/Git.cpp src/core/CommandLine.cpp src/core/Shell.cpp
if errorlevel 1 exit /b 1
echo Built gitsim.exe
