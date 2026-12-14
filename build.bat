@echo off
setlocal
rem Build combat-wraith through CMake so the source list, the link libraries and
rem the compiler warnings come from one place. The CMake bundled with Visual
rem Studio is used first; a cmake on PATH is the fallback.
set "CMAKE="
if exist "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "CMAKE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not defined CMAKE if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "CMAKE=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not defined CMAKE for /f "delims=" %%C in ('where cmake 2^>nul') do if not defined CMAKE set "CMAKE=%%C"
if not defined CMAKE (
  echo [build] cmake not found - install the Visual Studio C++ desktop workload
  exit /b 1
)

set /p WRAITH_VERSION=<.github\version
if not defined WRAITH_VERSION (
  echo [build] .github\version is missing
  exit /b 1
)

if not exist build mkdir build

"%CMAKE%" -S . -B build -A x64
if errorlevel 1 exit /b 1
"%CMAKE%" --build build --config Release
if errorlevel 1 exit /b 1

rem run.bat and prepare.bat read build\combat-wraith.exe, so keep a copy there.
copy /y build\Release\combat-wraith.exe build\combat-wraith.exe >nul
if exist build\Release\offsets.json copy /y build\Release\offsets.json build\offsets.json >nul
echo [build] build\combat-wraith.exe (version %WRAITH_VERSION%)
