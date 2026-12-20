@echo off
rem Builds the host SDK target %1 (default: rexglue) in sdk\out\win-amd64; configures it first if needed.
call "%~dp0pc_env.bat" || exit /b 1
if not exist "%~dp0..\sdk\out\win-amd64\CMakeCache.txt" call "%~dp0cfg_host.bat" || exit /b 1
set "TGT=%1"
if "%TGT%"=="" set "TGT=rexglue"
cmake --build "%~dp0..\sdk\out\win-amd64" --target %TGT% -j %NUMBER_OF_PROCESSORS%
