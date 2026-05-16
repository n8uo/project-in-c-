@echo off
set "PATH=C:\MinGW\bin;%PATH%"
echo Building System Optimizer...
g++ main.cpp -o SystemOptimizer.exe -mwindows -static-libgcc -static-libstdc++ -lgdiplus -lole32 -lgdi32 -luser32 -lpsapi -lpowrprof -ladvapi32 -lshell32 -lws2_32
if %errorlevel% neq 0 (
    echo [ERROR] Build failed! Check your C++ code.
    pause
    exit /b %errorlevel%
)
echo [SUCCESS] Build succeeded! Launching...
start SystemOptimizer.exe
