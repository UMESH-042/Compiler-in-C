@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not exist build exit /b 1
set "TEMP=%CD%\build"
set "TMP=%TEMP%"
if not defined LLVM_MINGW set "LLVM_MINGW=D:\Tools\llvm-mingw"
set "PATH=%LLVM_MINGW%\bin;%PATH%"
if not exist "%LLVM_MINGW%\bin\clang++.exe" (
    echo Expected %LLVM_MINGW%\bin\clang++.exe. See README.md.
    exit /b 1
)
set "FLAGS=-std=c++17 -Wall -Wextra -Isrc -static -O1"
set "FRONT=src\lexer.cpp src\preprocess.cpp src\parser.cpp src\ast.cpp"
clang++.exe %FLAGS% %FRONT% src\main.cpp src\semantic.cpp src\ir.cpp src\x86.cpp src\image.cpp -o build\cppcompiler.exe
if errorlevel 1 exit /b 1
if /i "%~1"=="build" exit /b 0
if /i "%~1"=="test" (
    clang++.exe %FLAGS% %FRONT% tests\frontend_tests.cpp -o build\frontend_tests.exe
    if errorlevel 1 exit /b 1
    build\frontend_tests.exe
    if errorlevel 1 exit /b 1
    powershell.exe -NoProfile -NonInteractive -File tests\windows.ps1
    if errorlevel 1 exit /b 1
    exit /b 0
)
build\cppcompiler.exe tests\hello.cpp -o build\hello.exe
if errorlevel 1 exit /b 1
build\hello.exe
exit /b %errorlevel%
