@echo off
setlocal

set "BUILD_DIR=build"
set "SDL3_PREFIX=%~dp0third_party\sdl3"
set "ONI_SDL=ON"

if /i "%~1"=="clean" (
    if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
    echo Cleaned %BUILD_DIR%.
    exit /b 0
)

if /i "%~1"=="rebuild" (
    if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
)

if /i "%~1"=="headless" (
    set "ONI_SDL=OFF"
    if exist "%BUILD_DIR%\CMakeCache.txt" del /q "%BUILD_DIR%\CMakeCache.txt"
)

where cmake >nul 2>&1 || (
    if exist "D:\mingw64\bin\cmake.exe" set "PATH=D:\mingw64\bin;%PATH%"
)

if not exist "%BUILD_DIR%\CMakeCache.txt" (
    if /i "%ONI_SDL%"=="ON" (
        cmake -S . -B "%BUILD_DIR%" -G Ninja -DONI_SDL=ON -DCMAKE_PREFIX_PATH="%SDL3_PREFIX%" -DCMAKE_BUILD_TYPE=Release
    ) else (
        cmake -S . -B "%BUILD_DIR%" -G Ninja -DONI_SDL=OFF -DCMAKE_BUILD_TYPE=Release
    )
    if errorlevel 1 exit /b %errorlevel%
)

cmake --build "%BUILD_DIR%" --parallel
if errorlevel 1 exit /b %errorlevel%

if /i "%ONI_SDL%"=="ON" (
    if not exist "%BUILD_DIR%\SDL3.dll" (
        copy /y "%SDL3_PREFIX%\bin\SDL3.dll" "%BUILD_DIR%\SDL3.dll" >nul
    )
)

echo Build complete: %BUILD_DIR%\oni.exe
