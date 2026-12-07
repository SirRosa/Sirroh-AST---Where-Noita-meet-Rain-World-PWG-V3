@echo off
setlocal
cd /d "%~dp0"
set TEMP=D:\GP040C\temp
set TMP=%TEMP%
if not exist "%TEMP%" mkdir "%TEMP%"
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "SRC=..\..\Plugins\AST_PWGv3\Source\AST_PWGv3"
set "BOX=D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0"
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"%SRC%\Public" /I"%SRC%\Private" /I"%BOX%\include" NativeMovingTraversalTests.cpp "%BOX%\lib\Win64\box2d.lib" /Fe:"%TEMP%\NativeMovingTraversalTests.exe" /Fo:"%TEMP%\NativeMovingTraversalTests.obj"
if errorlevel 1 exit /b 1
"%TEMP%\NativeMovingTraversalTests.exe"
exit /b %errorlevel%
