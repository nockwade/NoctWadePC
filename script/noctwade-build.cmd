@echo off
setlocal
cd /d "%~dp0.."
if not defined VCToolsInstallDir call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44
if errorlevel 1 exit /b 1
set "OPENSSL_ROOT_DIR=%CD%\qtsdk\openssl"
set /p NW_VERSION=<script\noctwade-version.txt
cmake -S . -B build -GNinja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=%NW_VERSION% "-DCMAKE_PREFIX_PATH=%CD%\qtsdk\Qt\lib\cmake" || exit /b 1
if not defined NOCTWADE_BUILD_JOBS set "NOCTWADE_BUILD_JOBS=6"
cmake --build build --parallel %NOCTWADE_BUILD_JOBS%
