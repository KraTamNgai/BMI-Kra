@echo off
chcp 65001 >nul
cd /d "%~dp0"
if not exist "bmi_server.exe" (
    echo Compiling C++ BMI Web Server...
    g++ -std=c++17 -O2 -Wall -Wextra "src/main.cpp" -o "bmi_server.exe" -lws2_32
)
echo Starting BMI Web Server on port 8080...
bmi_server.exe 8080
pause
