@echo off
setlocal
cd /d "D:\0 Sirro\Reports\GP-031-B"
set TEMP=%CD%\tmp
set TMP=%CD%\tmp
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /DNOMINMAX /I src /Fo:bin\F5Tests.obj /Fe:bin\F5Tests.exe tests\Tests.cpp /link Psapi.lib
exit /b %errorlevel%
