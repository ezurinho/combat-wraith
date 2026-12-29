@echo off
setlocal
set "VS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
call "%VS%" >nul
if errorlevel 1 (
  echo [tests] vcvars not found - open a Developer Command Prompt instead
  exit /b 1
)

if not exist build mkdir build
if not exist build\tests mkdir build\tests

cl /nologo /std:c++20 /EHsc /W4 /permissive- /utf-8 /O2 /MD ^
  /I src /I third_party/json ^
  tests.cpp fixture.cpp src\config.cpp src\settings.cpp src\modes.cpp src\keys.cpp ^
  /Fe:build\combat-wraith-tests.exe /Fo:build\tests\ ^
  /link user32.lib
if errorlevel 1 exit /b 1

build\combat-wraith-tests.exe
exit /b %errorlevel%
