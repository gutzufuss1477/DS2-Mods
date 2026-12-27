@echo off
setlocal
cmake -S "%~dp0.." -B "%~dp0..\build\llvm" -G "Visual Studio 17 2022" -A x64 -T ClangCL %*
if errorlevel 1 exit /b 1
cmake --build "%~dp0..\build\llvm" --config Release --parallel
exit /b %errorlevel%
