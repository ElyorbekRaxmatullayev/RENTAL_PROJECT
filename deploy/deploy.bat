@echo off
rem Puts the web folder on the server. Run it from anywhere:  deploy\deploy.bat [key.pem] [user] [server]
rem It uploads web\ and deploy\server-update.sh, then runs that script on the server with sudo.
setlocal
cd /d "%~dp0.."

set "KEY=%~1"
set "RUSER=%~2"
set "HOST=%~3"
if "%RUSER%"=="" set "RUSER=ubuntu"
if "%HOST%"=="" set "HOST=3.70.54.111"

if not "%KEY%"=="" goto havekey
set /p "KEY=Drag the .pem key file into this window and press Enter: "
:havekey
set "KEY=%KEY:"=%"
if not exist "%KEY%" goto nokey

where ssh >nul 2>nul
if errorlevel 1 goto nossh

echo Packing web\ ...
tar -czf "%TEMP%\rental-web.tgz" -C web .
if errorlevel 1 goto failed

echo Uploading to %RUSER%@%HOST% ...
scp -o StrictHostKeyChecking=accept-new -i "%KEY%" "%TEMP%\rental-web.tgz" deploy\server-update.sh %RUSER%@%HOST%:/tmp/
if errorlevel 1 goto failed

echo Updating the server ...
ssh -o StrictHostKeyChecking=accept-new -i "%KEY%" %RUSER%@%HOST% "sed -i 's/\r$//' /tmp/server-update.sh && sudo sh /tmp/server-update.sh; R=$?; rm -f /tmp/server-update.sh; exit $R"
if errorlevel 1 goto failed

del "%TEMP%\rental-web.tgz" >nul 2>nul
echo.
echo Finished. Open the site and press Ctrl+F5.
pause
exit /b 0

:nokey
echo The key file was not found: %KEY%
pause
exit /b 1

:nossh
echo The ssh program was not found. Turn on "OpenSSH Client" in Windows optional features.
pause
exit /b 1

:failed
echo.
echo It did not finish. If it says "Permission denied", try the other key or another user name:
echo   deploy\deploy.bat path\to\key.pem ec2-user
pause
exit /b 1
