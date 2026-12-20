@echo off
rem Configures the host SDK (the code generator rexglue.exe) in sdk\out\win-amd64, where codegen.ps1 looks for it.
call "%~dp0pc_env.bat" || exit /b 1
cmake -S "%~dp0..\sdk" -B "%~dp0..\sdk\out\win-amd64" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF
