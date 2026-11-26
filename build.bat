@echo off
setlocal
set "VS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
call "%VS%" >nul
if errorlevel 1 (
  echo [build] vcvars not found - open a Developer Command Prompt instead
  exit /b 1
)

if not exist build mkdir build

cl /nologo /std:c++20 /EHsc /W4 /permissive- /utf-8 /O2 /MD ^
  /I src /I third_party/imgui /I third_party/imgui/backends /I third_party/json ^
  src\main.cpp src\config.cpp src\gameplay.cpp src\render.cpp src\modes.cpp src\trace.cpp ^
  src\fonts_poppins.cpp ^
  third_party\imgui\imgui.cpp ^
  third_party\imgui\imgui_draw.cpp ^
  third_party\imgui\imgui_tables.cpp ^
  third_party\imgui\imgui_widgets.cpp ^
  third_party\imgui\backends\imgui_impl_dx11.cpp ^
  third_party\imgui\backends\imgui_impl_win32.cpp ^
  /Fe:build\combat-wraith.exe /Fo:build\ ^
  /link d3d11.lib dxgi.lib dwmapi.lib user32.lib gdi32.lib shell32.lib
if errorlevel 1 exit /b 1

copy /y offsets.json build\offsets.json >nul
echo [build] build\combat-wraith.exe ready
endlocal
