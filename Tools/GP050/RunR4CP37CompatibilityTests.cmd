@echo off
setlocal
cd /d "%~dp0"
if "%~1"=="" exit /b 2
if not exist out mkdir out
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" R4CP37CompatibilityTests.cpp /Fe:out\R4CP37CompatibilityTests.exe /Fo:out\R4CP37CompatibilityTests.obj
if errorlevel 1 exit /b %errorlevel%
out\R4CP37CompatibilityTests.exe "%~1" "out\r4-cp37-%RANDOM%-%RANDOM%"
exit /b %errorlevel%
