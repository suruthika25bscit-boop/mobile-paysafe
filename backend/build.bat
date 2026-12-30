@echo off
setlocal
set GPP=C:\msys64\ucrt64\bin\g++.exe
if not exist "%GPP%" set GPP=g++

"%GPP%" -std=c++17 -O2 -Wall -Wextra -Iinclude src\server.cpp -o paysafe_server.exe -lsqlite3 -lws2_32 -pthread
if %ERRORLEVEL% neq 0 (
    echo [ERROR] Build failed!
    exit /b 1
)
echo [OK] Built paysafe_server.exe successfully.
