@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b %errorlevel%
set "recovered_cmake=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "recovered_ctest=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"
set "recovered_ninja=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
"%recovered_cmake%" -S "%~dp0." -B "%~dp0build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_MAKE_PROGRAM=%recovered_ninja%"
if errorlevel 1 exit /b %errorlevel%
"%recovered_cmake%" --build "%~dp0build" --parallel 4
if errorlevel 1 exit /b %errorlevel%
"%recovered_ctest%" --test-dir "%~dp0build" --output-on-failure
if errorlevel 1 exit /b %errorlevel%
node "%~dp0frontend\build.cjs"
if errorlevel 1 exit /b %errorlevel%
node --check "%~dp0frontend\src\app.js"
exit /b %errorlevel%
