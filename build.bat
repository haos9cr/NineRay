@echo off
REM Build NineRay with MSVC (Release, static CRT). Double-click is fine: Visual Studio
REM is found by itself (vswhere), a Developer Command Prompt is not needed.
setlocal
cd /d "%~dp0"

where cl >nul 2>nul
if not errorlevel 1 goto :have_cl
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :no_vs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :no_vs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
where cl >nul 2>nul
if errorlevel 1 goto :no_vs
:have_cl

if not exist build mkdir build
echo Compiling resources...
rc /nologo /fo build\app.res res\app.rc
if errorlevel 1 goto :failed

echo Compiling NineRay (Release, static CRT)...
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX ^
   /Fe:build\NineRay.exe /Fo:build\ ^
   src\main.cpp src\platform.cpp src\sysproxy.cpp src\unzip.cpp src\tester.cpp src\links.cpp src\rules.cpp src\xrayconf.cpp src\singconf.cpp src\core.cpp build\app.res ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /DEBUG:NONE /Brepro
if errorlevel 1 goto :failed

echo.
echo Build OK -^> build\NineRay.exe
set "RC=0"
goto :end

:no_vs
echo Visual Studio with the "Desktop development with C++" workload was not found.
set "RC=1"
goto :end

:failed
echo.
echo Build FAILED.
set "RC=1"

:end
if not defined CI pause
endlocal & exit /b %RC%
