@echo off
setlocal

rem Builds the native DOM plugin:  build\oni_dom.dll   (needs MinGW-w64 gcc on PATH)
rem   build_dom.bat          build
rem   build_dom.bat clean    remove generated files
rem   build_dom.bat test     build, then run examples\dom_demo.js with build\oni.exe (headless)

set "BUILD_DIR=build"

if /i "%~1"=="clean" (
    if exist "%BUILD_DIR%\oni_dom.dll"      del /q "%BUILD_DIR%\oni_dom.dll"
    if exist "%BUILD_DIR%\gen_dom_js.c"     del /q "%BUILD_DIR%\gen_dom_js.c"
    if exist "%BUILD_DIR%\embed_dom.exe"    del /q "%BUILD_DIR%\embed_dom.exe"
    echo Cleaned oni_dom outputs.
    exit /b 0
)

where gcc >nul 2>&1 || (
    if exist "D:\mingw64\bin\gcc.exe" set "PATH=D:\mingw64\bin;%PATH%"
)
where gcc >nul 2>&1 || (
    echo error: gcc not found. Install MinGW-w64 and add it to PATH.
    exit /b 1
)

if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

rem 1. embedder tool (turns plugins\oni_dom.js into a C byte array)
gcc -O1 -o "%BUILD_DIR%\embed_dom.exe" tools\embed.c
if errorlevel 1 exit /b %errorlevel%

rem 2. embed the JS DOM layer
"%BUILD_DIR%\embed_dom.exe" plugins\oni_dom.js "%BUILD_DIR%\gen_dom_js.c" oni_dom_js
if errorlevel 1 exit /b %errorlevel%

rem 3. compile the plugin DLL (no link dependency on oni.exe / QuickJS)
gcc -shared -O2 -Wall -Wno-unused-function -Wno-misleading-indentation -Iinclude ^
    plugins\oni_dom.c "%BUILD_DIR%\gen_dom_js.c" -o "%BUILD_DIR%\oni_dom.dll" -static-libgcc
if errorlevel 1 exit /b %errorlevel%

echo Build complete: %BUILD_DIR%\oni_dom.dll

if /i "%~1"=="test" (
    if not exist "%BUILD_DIR%\oni.exe" (
        echo error: %BUILD_DIR%\oni.exe not found - run build.bat first.
        exit /b 1
    )
    "%BUILD_DIR%\oni.exe" --headless examples\dom_demo.js
    exit /b %errorlevel%
)
