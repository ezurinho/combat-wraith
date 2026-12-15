@echo off
setlocal
set "VS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
call "%VS%" >nul
if errorlevel 1 (
  echo [replay] vcvars not found - open a Developer Command Prompt instead
  exit /b 1
)

set /p WRAITH_VERSION=<.github\version
if not defined WRAITH_VERSION (
  echo [replay] .github\version is missing
  exit /b 1
)
if not exist build mkdir build
if not exist build\replay-test mkdir build\replay-test

rem The replay test prints its version in the page, so the binary has to carry
rem the same number as the app instead of the "dev" fallback.
cl /nologo /std:c++20 /EHsc /W4 /permissive- /utf-8 /O2 /MD /DWRAITH_VERSION=\"%WRAITH_VERSION%\" ^
  /I src /I third_party\json ^
  src\replay.cpp src\replay_page.cpp src\replay_css.cpp src\replay_script.cpp src\replay_util.cpp src\replay_test.cpp ^
  /Fe:build\replay-test.exe /Fo:build\replay-test\
if errorlevel 1 exit /b 1
echo [replay] build\replay-test.exe ready for %WRAITH_VERSION%
endlocal
