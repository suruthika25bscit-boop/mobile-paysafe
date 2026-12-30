@echo off
title PaySafe - Backend & Flutter Launcher
setlocal EnableDelayedExpansion
cd /d "%~dp0"

echo ==================================================
echo   PaySafe UPI Safety Awareness - Launcher
echo ==================================================

if not exist "backend\paysafe_server.exe" (
    echo [1/3] Compiling C++ SQLite REST Backend...
    pushd backend
    call build.bat
    if errorlevel 1 (
        echo [ERROR] Failed to compile C++ backend.
        pause
        exit /b 1
    )
    popd
)

echo [2/3] Starting PaySafe C++ Backend on 0.0.0.0:8080...
start "PaySafe C++ Backend" cmd /k "cd /d "%~dp0backend" && paysafe_server.exe 8080 paysafe.db"

timeout /t 2 /nobreak >nul

echo.
echo Backend Endpoints:
echo   - Localhost (PC/Web):      http://127.0.0.1:8080/api/health
echo   - Android Emulator:        http://10.0.2.2:8080/api/health
for /f "tokens=2 delims=:" %%a in ('ipconfig ^| findstr /R /C:"IPv4 Address"') do (
    set IP=%%a
    set IP=!IP: =!
    echo   - LAN (Physical Mobile):   http://!IP!:8080/api/health
)
echo.

if exist "windows_app\paysafe.exe" (
    echo [3/3] Launching PaySafe Windows Desktop App...
    start "PaySafe App" "%~dp0windows_app\paysafe.exe"
) else (
    where flutter >nul 2>nul
    if !ERRORLEVEL! equ 0 (
        echo [3/3] Launching Flutter Application...
        cd /d "%~dp0flutter_app"
        flutter pub get
        flutter run
    ) else (
        echo [3/3] Backend is running! Opening health endpoint in browser...
        start http://127.0.0.1:8080/api/health
    )
)

endlocal
