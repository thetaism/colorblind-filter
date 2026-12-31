@echo off
setlocal enabledelayedexpansion

echo === Building Color Filters for Windows 10 ===
if not exist build mkdir build

where cl >nul 2>nul
if %ERRORLEVEL%==0 (
    echo Detected MSVC compiler ^(cl.exe^).
    rc /nologo /fo build\app.res src\app.rc
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    cl /nologo /std:c++17 /O2 /W4 /permissive- /EHsc ^
       /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
       /Isrc ^
       src\main.cpp src\color_math.cpp src\magnifier.cpp src\settings.cpp src\app_icon.cpp ^
       build\app.res ^
       /Fe:build\Win10ColorFilters.exe ^
       /Fo:build\ ^
       /link /SUBSYSTEM:WINDOWS /MANIFEST:NO user32.lib gdi32.lib advapi32.lib comctl32.lib shell32.lib
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    cl /nologo /std:c++17 /O2 /W4 /permissive- /EHsc /Isrc ^
       src\color_math.cpp tests\test_color_math.cpp ^
       /Fe:build\test_color_math.exe /Fo:build\
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    echo.
    echo Running unit tests...
    build\test_color_math.exe
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    echo.
    echo Built successfully: build\Win10ColorFilters.exe
    exit /b 0
)

where g++ >nul 2>nul
if %ERRORLEVEL%==0 (
    echo Detected MinGW-w64 compiler ^(g++^).
    windres src\app.rc -O coff -o build\app.res
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    g++ -std=c++17 -O2 -Wall -Wextra -mwindows ^
        -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN ^
        -Isrc ^
        src\main.cpp src\color_math.cpp src\magnifier.cpp src\settings.cpp src\app_icon.cpp ^
        build\app.res ^
        -o build\Win10ColorFilters.exe ^
        -static-libgcc -static-libstdc++ ^
        -luser32 -lgdi32 -ladvapi32 -lcomctl32 -lshell32
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc ^
        src\color_math.cpp tests\test_color_math.cpp ^
        -o build\test_color_math.exe
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    echo.
    echo Running unit tests...
    build\test_color_math.exe
    if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

    echo.
    echo Built successfully: build\Win10ColorFilters.exe
    exit /b 0
)

echo ERROR: Neither MSVC ^(cl.exe^) nor MinGW-w64 ^(g++^) was found on PATH.
echo Run this script from a "Developer Command Prompt for VS" or install MSYS2 MinGW-w64.
exit /b 1
