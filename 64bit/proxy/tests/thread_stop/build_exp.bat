@echo off
rem 0812: builds the loader-lock experiment (x86) into %1 (default F:\c5-64bit-work\0812\exp).
setlocal
set VSCMD_SKIP_SENDTELEMETRY=1
set OUT=%~1
if "%OUT%"=="" set OUT=F:\c5-64bit-work\0812\exp
if not exist "%OUT%" mkdir "%OUT%"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
"C:\Program Files\LLVM\bin\clang-cl.exe" --target=i686-pc-windows-msvc /nologo /O2 /MD /LD /DEXP_DLL "%~dp0exp_loaderlock.cpp" /Fe:"%OUT%\exp_loaderlock.dll" /Fo:"%OUT%\exp_dll.obj" || exit /b 1
"C:\Program Files\LLVM\bin\clang-cl.exe" --target=i686-pc-windows-msvc /nologo /O2 /MD "%~dp0exp_loaderlock.cpp" /Fe:"%OUT%\exp_loaderlock_host.exe" /Fo:"%OUT%\exp_host.obj" || exit /b 1
echo built %OUT%
