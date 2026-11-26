@echo off
rem Double-click or run from anywhere: waits for a match, dumps the reachable
rem objects, calibrates and writes offsets.json. Everything lands in prepare.txt.
setlocal
pushd "%~dp0"

if not exist build\combat-wraith.exe (
  echo [prepare] build\combat-wraith.exe is missing - run build.bat first
  popd
  pause
  exit /b 1
)

echo [prepare] waiting for a match. Leave this window open and queue up.
echo [prepare] output goes to prepare.txt
build\combat-wraith.exe --prepare > prepare.txt 2>&1
echo.
echo [prepare] done - share prepare.txt
type prepare.txt | findstr /C:"[state]" /C:"[calibrate]" /C:"[classes] transform" /C:"[prepare]"
popd
pause
