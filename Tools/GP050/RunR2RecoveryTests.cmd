@echo off
setlocal
cd /d "%~dp0"
if "%~1"=="" exit /b 2
if not exist out mkdir out
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
set BOX=D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"..\..\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" /I"%BOX%\include" R2RecoveryTests.cpp "%BOX%\lib\Win64\box2d.lib" /Fe:out\R2RecoveryTests.exe /Fo:out\R2RecoveryTests.obj
if errorlevel 1 exit /b %errorlevel%
python RunR2RecoveryTests.py "%~1" "%~2"
exit /b %errorlevel%
