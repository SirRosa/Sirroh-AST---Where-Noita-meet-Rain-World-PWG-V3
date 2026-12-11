@echo off
setlocal
cd /d "%~dp0"
if not exist "%~dp0out" mkdir "%~dp0out"
set PUB=..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public
if not exist "%PUB%\Integration\GP050ToolIntake.h" (
  if not exist out\main\Integration mkdir out\main\Integration
  git show a1f72ae06a250f53890bf5a1b04e2ae8d5192371:Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Integration/GP050ToolIntake.h > out\main\Integration\GP050ToolIntake.h
  if errorlevel 1 exit /b 1
)
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"%PUB%" /Iout\main RequestIdentityTests.cpp /Fe:out\RequestIdentityTests.exe /Fo:out\RequestIdentityTests.obj
if errorlevel 1 exit /b %errorlevel%
out\RequestIdentityTests.exe
exit /b %errorlevel%
