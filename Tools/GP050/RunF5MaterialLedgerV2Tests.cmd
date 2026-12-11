@echo off
setlocal
cd /d "%~dp0"
if not exist out mkdir out
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" F5MaterialLedgerV2Tests.cpp /Fe:out\F5MaterialLedgerV2Tests.exe /Fo:out\F5MaterialLedgerV2Tests.obj
if errorlevel 1 exit /b %errorlevel%
out\F5MaterialLedgerV2Tests.exe
exit /b %errorlevel%
