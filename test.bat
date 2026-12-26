@echo off
setlocal

set "PF86=%ProgramFiles(x86)%"
set "VSWHERE=%PF86%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found.
    if not defined CI pause
    exit /b 1
)

for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"

call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"

echo Building unit tests...
cl /nologo /utf-8 /std:c++17 /DUNICODE /D_UNICODE /EHsc /O2 /MT /W4 /WX ^
   tests\tests.cpp ^
   src\core\keyword.cpp src\core\hotkey.cpp src\core\settings.cpp src\core\guidance.cpp ^
   src\core\ui_state.cpp src\ui\config_io.cpp ^
   /link /SUBSYSTEM:CONSOLE /OUT:CursorLockTests.exe

if errorlevel 1 (
    echo.
    echo [FAILED] Test build error.
    if not defined CI pause
    exit /b 1
)

del /q *.obj >nul 2>&1
echo.
echo Running unit tests...
echo.
CursorLockTests.exe
set "RC=%ERRORLEVEL%"

echo.
if "%RC%"=="0" ( echo [OK] All tests passed. ) else ( echo [FAILED] Some tests failed. Exit code = %RC% )
if not defined CI pause
exit /b %RC%
