@echo off
rem Sets up the Windows host toolchain for building saintsrow-nx without a Visual Studio C++ install:
rem   - LLVM clang/lld (official Windows release) driving the MSVC ABI (-target x86_64-pc-windows-msvc)
rem   - MSVC CRT + Windows SDK headers/libs fetched with xwin (https://github.com/Jake-Shadle/xwin), given to clang and
rem     lld-link through INCLUDE / LIB
rem   - native CMake 4.x and Ninja 1.13 (never the MSYS2 cmake: it mangles Windows paths)
rem   - Python 3.14 with xxhash, Pillow and numpy
rem SR_TOOLS names the folder holding llvm\, xwin\, cmake\, ninja\ and python\ (default: the folder next to the repo).
rem Usage: call tools\pc_env.bat, then run cmake with %REX_CMAKE_COMPILERS%.
if "%SR_TOOLS%"=="" set "SR_TOOLS=%~dp0..\..\tools"
for %%I in ("%SR_TOOLS%") do set "SR_TOOLS=%%~fI"
if not exist "%SR_TOOLS%\llvm\bin\clang.exe" (
  echo pc_env: no clang in "%SR_TOOLS%\llvm\bin": set SR_TOOLS 1>&2
  exit /b 1
)
set "XWIN=%SR_TOOLS%\xwin"
set "INCLUDE=%XWIN%\crt\include;%XWIN%\sdk\include\ucrt;%XWIN%\sdk\include\um;%XWIN%\sdk\include\shared;%XWIN%\sdk\include\winrt"
set "LIB=%XWIN%\crt\lib\x86_64;%XWIN%\sdk\lib\ucrt\x86_64;%XWIN%\sdk\lib\um\x86_64"
set "PATH=%SR_TOOLS%\cmake\bin;%SR_TOOLS%\ninja;%SR_TOOLS%\python;%SR_TOOLS%\llvm\bin;%PATH%"
set "LLVM_BIN=%SR_TOOLS:\=/%/llvm/bin"
set "SR_PY=%SR_TOOLS:\=/%/python/python.exe"
set REX_CMAKE_COMPILERS=-DCMAKE_C_COMPILER=%LLVM_BIN%/clang.exe -DCMAKE_CXX_COMPILER=%LLVM_BIN%/clang++.exe -DCMAKE_C_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_LINKER_TYPE=LLD -DCMAKE_RC_COMPILER=%LLVM_BIN%/llvm-rc.exe -DCMAKE_MT=%LLVM_BIN%/llvm-mt.exe -DCMAKE_AR=%LLVM_BIN%/llvm-ar.exe "-DCMAKE_C_FLAGS=-march=x86-64-v2" "-DCMAKE_CXX_FLAGS=-march=x86-64-v2" -DPYTHON_EXECUTABLE=%SR_PY% -DPython3_EXECUTABLE=%SR_PY%
rem The code generator writes the loaded game image here (tools\post_codegen.py: ro_constants.py and the entry modes
rem of flush_mode_flow.py read it). Game data: never committed or distributed.
set "REXGLUE_DUMP_IMAGE=%~dp0..\out\renut_image.bin"
