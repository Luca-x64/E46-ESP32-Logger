@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64
cd /d "%~dp0.."
cl /nologo /std:c++17 /EHsc /W4 /Iinclude tests\ftdi_tests.cpp /Febuild\ftdi_tests.exe /Fobuild\ftdi_tests.obj
if errorlevel 1 exit /b 1
build\ftdi_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /Itests\usb_mock /Iinclude tests\ftdi_host_tests.cpp /Febuild\ftdi_host_tests.exe /Fobuild\ftdi_host_tests.obj
if errorlevel 1 exit /b 1
build\ftdi_host_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /Iinclude tests\ms42_ds2_tests.cpp /Febuild\ms42_ds2_tests.exe /Fobuild\ms42_ds2_tests.obj
if errorlevel 1 exit /b 1
build\ms42_ds2_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /Iinclude tests\ms42_analog_tests.cpp /Febuild\ms42_analog_tests.exe /Fobuild\ms42_analog_tests.obj
if errorlevel 1 exit /b 1
build\ms42_analog_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /Iinclude /Ilib\CarCore tests\ms42_monitor_tests.cpp /Febuild\ms42_monitor_tests.exe /Fobuild\ms42_monitor_tests.obj
if errorlevel 1 exit /b 1
build\ms42_monitor_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /Iinclude scripts\ms42_decode.cpp /Febuild\ms42_decode.exe /Fobuild\ms42_decode.obj
exit /b %errorlevel%
