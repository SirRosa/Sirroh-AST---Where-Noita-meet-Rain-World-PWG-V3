@echo off
setlocal
cd /d "%~dp0"
if not exist out mkdir out
set PUB=..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public
set PRIV=..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Private
set BOX=D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0
if not exist "%PUB%\Integration\GP050ToolIntake.h" (
 if not exist out\main\Integration mkdir out\main\Integration
 git show a1f72ae06a250f53890bf5a1b04e2ae8d5192371:Plugins/AST_PWGv3/Source/AST_PWGv3/Public/Integration/GP050ToolIntake.h > out\main\Integration\GP050ToolIntake.h
 if errorlevel 1 exit /b 1
)
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"%PUB%" /I"%PRIV%" /Iout\main /I"%BOX%\include" RequestIdentityF5Tests.cpp "%BOX%\lib\Win64\box2d.lib" /Fe:out\RequestIdentityF5Tests.exe /Fo:out\RequestIdentityF5Tests.obj
if errorlevel 1 exit /b %errorlevel%
out\RequestIdentityF5Tests.exe "out\wal-%RANDOM%-%RANDOM%"
exit /b %errorlevel%
