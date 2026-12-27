@echo off
setlocal EnableExtensions
cd /d "%~dp0\.."
if not exist build mkdir build
ml64.exe /nologo /c /Fo"build\hook_probe.obj" "tests\hook_probe.asm"
if errorlevel 1 exit /b 1
cl.exe /nologo /O2 /W4 /MT /std:c++17 /EHsc /Fo"build\native_hooks_test.obj" /Fe"build\native_hooks_test.exe" "tests\native_hooks_test.cpp" "build\hook_probe.obj" kernel32.lib
if errorlevel 1 exit /b 1
"build\native_hooks_test.exe"
exit /b %errorlevel%
