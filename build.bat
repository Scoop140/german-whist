@echo off
rem ======================================================================
rem  GERMAN WHIST 1.0 - Windows release build
rem
rem  Requirements:
rem    * MinGW-w64 (gcc, mingw32-make, windres) on the PATH
rem    * CMake 3.16 or later on the PATH
rem    * SDL2 MinGW development package (SDL2-devel-2.x-mingw.tar.gz from
rem      https://github.com/libsdl-org/SDL/releases), unpacked somewhere.
rem      Set SDL2_ROOT to the unpacked package folder, for example:
rem         set SDL2_ROOT=C:\SDL2-2.30.10
rem
rem  Steps: verify tools, configure, compile (resources embedded), link
rem  statically, run automated tests, package the distribution.
rem ======================================================================
setlocal

echo [1/7] Checking for required tools...
where gcc >nul 2>nul || (echo ERROR: gcc ^(MinGW-w64^) not found on PATH. & exit /b 1)
where cmake >nul 2>nul || (echo ERROR: cmake not found on PATH. & exit /b 1)
where mingw32-make >nul 2>nul || (echo ERROR: mingw32-make not found on PATH. & exit /b 1)
if "%SDL2_ROOT%"=="" (echo ERROR: set SDL2_ROOT to the unpacked SDL2 MinGW development package. & exit /b 1)
if not exist "%SDL2_ROOT%\x86_64-w64-mingw32\lib\libSDL2.a" (echo ERROR: libSDL2.a not found under %SDL2_ROOT%\x86_64-w64-mingw32\lib. & exit /b 1)

echo [2/7] Configuring...
if not exist build-win mkdir build-win
cmake -S . -B build-win -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DSDL2_ROOT="%SDL2_ROOT%" || exit /b 1

echo [3/7] Compiling sources and embedding resources...
echo [4/7] Linking...
cmake --build build-win --config Release -j 4 || exit /b 1

echo [5/7] Running automated tests...
pushd build-win
gw_tests.exe 1000 20 60 > TEST-OUTPUT.txt
set TESTRESULT=%ERRORLEVEL%
type TEST-OUTPUT.txt
popd
if not "%TESTRESULT%"=="0" (echo ERROR: automated tests failed. & exit /b 1)

echo [6/7] Producing release executable...
strip build-win\GermanWhist.exe 2>nul

echo [7/7] Packaging GermanWhist-1.0-Windows.zip...
if exist dist rmdir /s /q dist
mkdir dist\GermanWhist
copy build-win\GermanWhist.exe dist\GermanWhist\ >nul
copy build-win\gw_tests.exe dist\GermanWhist\ >nul
copy dist-files\README.TXT dist\GermanWhist\ >nul
copy dist-files\CHANGELOG.TXT dist\GermanWhist\ >nul
copy dist-files\RUN-TESTS.BAT dist\GermanWhist\ >nul
copy LICENSE.txt dist\GermanWhist\ >nul
copy docs\GermanWhist-UserManual.pdf dist\GermanWhist\ >nul
powershell -NoProfile -Command "Compress-Archive -Force -Path dist\GermanWhist -DestinationPath GermanWhist-1.0-Windows.zip" || exit /b 1

echo.
echo DONE. GermanWhist.exe and GermanWhist-1.0-Windows.zip are ready.
endlocal
