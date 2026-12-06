@echo off
rem Starts the temperature backend (Node.js). Double-click this file.
cd /d "%~dp0"

where node >nul 2>nul
if errorlevel 1 (
    echo Node.js was not found. Install the LTS version from nodejs.org, then run this file again.
    pause
    exit /b 1
)

if not exist node_modules (
    echo Installing packages, first time only...
    call npm install
    if errorlevel 1 (
        echo Installing the packages failed. Check your internet connection.
        pause
        exit /b 1
    )
)

rem Use the same API key as the old Python backend, so the Pico keeps working.
if not exist .env if exist "..\temp-backend\.env" (
    copy "..\temp-backend\.env" .env >nul
    echo Copied .env with the API key from the temp-backend folder.
)

if not exist .env (
    node -e "require('fs').writeFileSync('.env', 'API_KEY=' + require('crypto').randomBytes(24).toString('base64url') + '\nDATABASE_PATH=readings.db\n')"
    echo Created .env with a new random API key.
)

rem Stop an old server (for example the Python one) that is still using port 8000.
for /f "tokens=5" %%p in ('netstat -ano ^| findstr /r /c:":8000 .*LISTENING"') do taskkill /f /pid %%p >nul 2>nul

echo.
echo Your API key, for the X-API-Key header in Postman:
findstr /b API_KEY .env
echo.
echo Dashboard:  http://localhost:8000
echo.
echo This computer's IP address, for SERVER_IP in the Pico's secrets.h:
ipconfig | findstr /c:"IPv4"
echo Press Ctrl+C to stop the server.
echo.
call npm start
pause
