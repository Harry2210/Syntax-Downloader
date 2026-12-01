@echo off
title Syntax Downloader
cd /d "%~dp0"

if not exist "build\syntax-downloader.exe" (
    echo Building Syntax Downloader (C++ / Win32)...
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 exit /b 1
    cmake --build build --target syntax-downloader
    if errorlevel 1 exit /b 1
)

start "" "%~dp0build\syntax-downloader.exe"
