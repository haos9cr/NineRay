@echo off
REM Test builds to find what antivirus ML flags. Each variant leaves out one more part:
REM   1-full.exe            everything
REM   2-no-picker.exe       without the running-apps list (window/program scan, icons)
REM   3-no-picker-more.exe  also without the file dialog and the other-VPN adapter check
REM Upload all three to VirusTotal and compare.
setlocal
cd /d "%~dp0\.."

where cl >nul 2>nul
if not errorlevel 1 goto :have_cl
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :no_vs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :no_vs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
:have_cl

if not exist build\variants\obj mkdir build\variants\obj
rc /nologo /fo build\variants\app.res res\app.rc
if errorlevel 1 goto :failed

call :one 1-full ""
if errorlevel 1 goto :failed
call :one 2-no-picker "/DNR_NO_PICKER"
if errorlevel 1 goto :failed
call :one 3-no-picker-more "/DNR_NO_PICKER /DNR_NO_BROWSE /DNR_NO_TUNCHECK"
if errorlevel 1 goto :failed

echo.
echo Done: build\variants\*.exe
goto :end

:one
echo Building %1...
del /q build\variants\obj\*.obj 2>nul
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX %~2 ^
   /Fe:build\variants\%1.exe /Fo:build\variants\obj\ ^
   src\main.cpp src\platform.cpp src\sysproxy.cpp src\unzip.cpp src\links.cpp src\rules.cpp src\xrayconf.cpp src\singconf.cpp src\core.cpp build\variants\app.res ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /DEBUG:NONE /Brepro
exit /b %ERRORLEVEL%

:no_vs
echo Visual Studio with the C++ workload was not found.
goto :end

:failed
echo Build FAILED.

:end
pause
endlocal
