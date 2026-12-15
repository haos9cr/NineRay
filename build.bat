@echo off
REM Build NineRay with the MSVC compiler.
REM Run this from a "x64 Native Tools Command Prompt for VS" (so cl.exe is on PATH).
setlocal
cd /d "%~dp0"
if not exist build mkdir build

echo Compiling resources...
rc /nologo /fo build\app.res res\app.rc
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo Compiling NineRay (Release, static CRT)...
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX ^
   /Fe:build\NineRay.exe /Fo:build\ ^
   src\main.cpp src\platform.cpp src\sysproxy.cpp src\unzip.cpp src\links.cpp src\rules.cpp src\xrayconf.cpp src\singconf.cpp src\core.cpp build\app.res ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO

if %ERRORLEVEL% neq 0 (
    echo.
    echo Build FAILED.
    exit /b %ERRORLEVEL%
)
echo.
echo Build OK -^> build\NineRay.exe
echo Xray / sing-box, Wintun and the rule lists are downloaded on first connect into build\core\
endlocal
