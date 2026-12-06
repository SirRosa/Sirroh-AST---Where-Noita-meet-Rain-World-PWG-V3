@echo off
setlocal
cd /d "%~dp0"
set TEMP=%CD%\tmp
set TMP=%CD%\tmp
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MD /DNOMINMAX /I src\Public /I src\Private /I box2d\include /Fo:tests\AsyncRuntime.obj /Fe:tests\AsyncRuntime.exe tests\AsyncRuntime.cpp box2d\lib\box2d.lib
exit /b %errorlevel%
