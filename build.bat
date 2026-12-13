@echo off
setlocal
set "VS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
call "%VS%" >nul
if errorlevel 1 (
  echo [build] vcvars not found - open a Developer Command Prompt instead
  exit /b 1
)

set /p WRAITH_VERSION=<.github\version
if not defined WRAITH_VERSION (
  echo [build] .github\version is missing
  exit /b 1
)

if not exist build mkdir build

rem The vendored ImGui is the kit's 1.90 WIP tree: it is not /W4-clean and its
rem settings header uses identifiers MSVC only accepts in non-conforming mode,
rem so it builds at /W0 while everything under src\ stays strict.
cl /nologo /c /std:c++20 /EHsc /W0 /utf-8 /O2 /MD ^
  /I third_party/imgui /I third_party/imgui/backends ^
  third_party\imgui\imgui.cpp ^
  third_party\imgui\imgui_draw.cpp ^
  third_party\imgui\imgui_tables.cpp ^
  third_party\imgui\imgui_widgets.cpp ^
  third_party\imgui\backends\imgui_impl_dx11.cpp ^
  third_party\imgui\backends\imgui_impl_win32.cpp ^
  /Fo:build\
if errorlevel 1 exit /b 1

cl /nologo /std:c++20 /EHsc /W4 /permissive- /utf-8 /O2 /MD /DWRAITH_VERSION=\"%WRAITH_VERSION%\" ^
  /I src /I third_party/imgui /I third_party/imgui/backends /I third_party/json ^
  src\main.cpp src\flags.cpp src\usage.cpp src\config.cpp src\gameplay.cpp src\render.cpp src\modes.cpp src\trace.cpp ^
  src\shot.cpp src\fonts_poppins.cpp src\menu.cpp src\menu_imgui.cpp src\keys.cpp src\settings.cpp src\replay.cpp ^
  build\imgui.obj build\imgui_draw.obj build\imgui_tables.obj build\imgui_widgets.obj ^
  build\imgui_impl_dx11.obj build\imgui_impl_win32.obj ^
  /Fe:build\combat-wraith.exe /Fo:build\ ^
  /link d3d11.lib dxgi.lib dwmapi.lib user32.lib gdi32.lib shell32.lib windowscodecs.lib ole32.lib
if errorlevel 1 exit /b 1

copy /y offsets.json build\offsets.json >nul
for /f "delims=" %%V in ('build\combat-wraith.exe --version') do set "REPORTED_VERSION=%%V"
if not defined REPORTED_VERSION (
  echo [build] combat-wraith.exe --version printed nothing
  exit /b 1
)
if not "%REPORTED_VERSION%"=="combat-wraith %WRAITH_VERSION%" (
  echo [build] version mismatch: "%REPORTED_VERSION%"
  exit /b 1
)
echo [build] %REPORTED_VERSION%
echo [build] build\combat-wraith.exe ready
endlocal
