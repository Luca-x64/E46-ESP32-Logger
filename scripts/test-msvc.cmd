@echo off
setlocal
if not defined VSCMD_VER (
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  call :setup_msvc
  if errorlevel 1 exit /b 1
)
cd /d "%~dp0.."
cmake -S . -B build\host-msvc -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Debug
if errorlevel 1 exit /b 1
cmake --build build\host-msvc
if errorlevel 1 exit /b 1
ctest --test-dir build\host-msvc --output-on-failure
exit /b %errorlevel%

:setup_msvc
if not exist "%VSWHERE%" (
  echo Install Visual Studio C++ Build Tools with CMake, or use CMake with another compiler.
  exit /b 1
)
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL exit /b 1
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64
exit /b %errorlevel%
