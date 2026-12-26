@echo off
setlocal

rem Locate latest Visual Studio installation via vswhere
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found. Please install Visual Studio with "Desktop development with C++".
    if not defined CI pause
    exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set "VSINSTALL=%%i"
)

if "%VSINSTALL%"=="" (
    echo [ERROR] Visual Studio C++ toolchain not found.
    if not defined CI pause
    exit /b 1
)

echo Using Visual Studio: %VSINSTALL%
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul

cd /d "%~dp0"

echo Compiling resources...
rc /nologo /fo CursorLock.res CursorLock.rc
if errorlevel 1 (
    echo.
    echo [FAILED] Resource compilation failed.
    if not defined CI pause
    exit /b 1
)

echo Compiling...
cl /nologo /std:c++17 /utf-8 /DUNICODE /D_UNICODE /EHsc /O2 /MT /W4 /WX ^
   CursorLock.res ^
   src\ui\mainwindow.cpp ^
   src\ui\renderer.cpp ^
   src\ui\proclist.cpp ^
   src\ui\tray.cpp ^
   src\ui\config_io.cpp ^
   src\ui\toast.cpp ^
   src\core\keyword.cpp ^
   src\core\hotkey.cpp ^
   src\core\settings.cpp ^
   src\core\guidance.cpp ^
   src\core\ui_state.cpp ^
   /link /SUBSYSTEM:WINDOWS /DELAYLOAD:gdiplus.dll /DELAY:UNLOAD /MANIFEST:EMBED /MANIFESTINPUT:CursorLock.manifest /OUT:CursorLock.exe

if errorlevel 1 (
    echo.
    echo [FAILED] Build failed.
    if not defined CI pause
    exit /b 1
)

del /q *.obj CursorLock.res 2>nul
echo.
echo [OK] CursorLock.exe built successfully.
if not defined CI pause
