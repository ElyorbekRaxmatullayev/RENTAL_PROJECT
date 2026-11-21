@echo off
rem Builds rental.exe with the Visual Studio C++ tools. Run it from anywhere.
setlocal
cd /d "%~dp0"

where cl >nul 2>nul
if not errorlevel 1 goto compile

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT goto novs
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul

:compile
if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /O2 /W3 /MT /utf-8 /Fobuild\ /Fe:rental.exe src\main.cpp src\db.cpp src\rental.cpp src\auth.cpp winsqlite3.lib
if errorlevel 1 exit /b 1
echo.
echo Built rental.exe. Start it with:  rental.exe
exit /b 0

:novs
echo Visual Studio C++ build tools were not found.
exit /b 1
