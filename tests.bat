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
if errorlevel 1 exit /b 1

rem 1.69.0: the repo agent tests: learning rules, real checks and the real cycle.
cl /nologo /std:c++20 /EHsc /W4 /permissive- /utf-8 /O2 /MD ^
  /I src /I third_party/json ^
  src\agent_test.cpp src\agent.cpp src\flags.cpp ^
  /Fe:build\combat-wraith-agent-test.exe /Fo:build\tests\
if errorlevel 1 exit /b 1

build\combat-wraith-agent-test.exe
exit /b %errorlevel%
