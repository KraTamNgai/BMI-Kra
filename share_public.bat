@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo Creating public HTTPS tunnel to local port 8080...
echo Make sure bmi_server.exe is already running (start_server.bat).
ssh -o StrictHostKeyChecking=no -o ServerAliveInterval=30 -R 80:127.0.0.1:8080 nokey@localhost.run
pause
