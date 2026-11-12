@echo off
setlocal
if not defined VSCMD_VER (
  if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat" (
    call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64
  ) else (
    echo Run from a Visual Studio Developer Command Prompt, or use CMake.
    exit /b 1
  )
)
cd /d "%~dp0.."
if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /W4 /Ilib\CarCore tests\core_tests.cpp /Febuild\car_tests.exe /Fobuild\core_tests.obj
if errorlevel 1 exit /b 1
build\car_tests.exe
exit /b %errorlevel%
