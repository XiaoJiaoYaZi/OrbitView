@echo off
setlocal
if not defined QTDIR set "QTDIR=D:\Qt\6.11.1\mingw_64"
if not defined QTTOOLS set "QTTOOLS=D:\Qt\Tools"
set "PATH=%QTDIR%\bin;%QTTOOLS%\mingw1310_64\bin;%QTTOOLS%\Ninja;D:\CMake\bin;%PATH%"
cd /d "%~dp0"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QTDIR%" || exit /b 1
cmake --build build -j 6 || exit /b 1
ctest --test-dir build --output-on-failure || exit /b 1
if /i "%~1"=="test" exit /b 0
if /i "%~1"=="package" (
  if not exist dist mkdir dist
  copy /Y build\OrbitView.exe dist\ >nul || exit /b 1
  copy /Y thirdparty\mapnative\windows\bin\*.dll dist\ >nul || exit /b 1
  if not exist dist\licenses\mapnative mkdir dist\licenses\mapnative
  copy /Y thirdparty\mapnative\windows\licenses\* dist\licenses\mapnative\ >nul || exit /b 1
  windeployqt --release --no-translations --qmldir src dist\OrbitView.exe || exit /b 1
  copy /Y vendor\LICENSE dist\SGP4-LICENSE.txt >nul
  copy /Y vendor\MapNative-LICENSE.md dist\ >nul
  copy /Y Starlink.cmd dist\ >nul || exit /b 1
  copy /Y README.md dist\ >nul
  if not exist dist\docs mkdir dist\docs
  for %%f in (glass.png categories.png portrait.png split.png apple.md) do (
    copy /Y docs\%%f dist\docs\ >nul || exit /b 1
  )
  exit /b 0
)
start "" build\OrbitView.exe %*
