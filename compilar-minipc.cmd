@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto usage
set "preset=windows"
set "out=C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Release"
if "%~1"=="" goto prepare
if /i "%~1"=="release" goto prepare
if /i not "%~1"=="debug" goto usage
set "preset=windows-debug"
set "out=C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Debug"

:prepare
if not exist "C:\BuildTools\Common7\Tools\VsDevCmd.bat" (
    echo Falta VsDevCmd.bat en C:\BuildTools. Consulta docs\COMPILACION.md. 1>&2
    exit /b 1
)
call "C:\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
cd /d "%~dp0" || exit /b 1
set "VCPKG_ROOT=%CD%\vcpkg"
if not exist "%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" (
    echo Falta el clon local de vcpkg. Consulta docs\COMPILACION.md. 1>&2
    exit /b 1
)
cmake --version || exit /b 1
cmake --preset "%preset%" -B "%out%" || exit /b 1
cmake --build "%out%" --parallel 4 || exit /b 1
echo Ejecutable: "%out%\transcriptor.exe"
ctest --test-dir "%out%" --output-on-failure --no-tests=error
exit /b %errorlevel%

:usage
echo Uso: compilar-minipc.cmd [release^|debug] 1>&2
exit /b 2
