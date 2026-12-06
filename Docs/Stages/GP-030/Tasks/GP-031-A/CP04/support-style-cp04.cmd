@echo off
cd /d "%~dp0"
if not exist temp mkdir temp
set TEMP=%CD%\temp
set TMP=%TEMP%
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"..\src\Public" /I"..\src\Private" /I"D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" StandingSupportStyleCP04.cpp "D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\lib\Win64\box2d.lib" /Fe:SupportStyleCP04.exe /Fo:SupportStyleCP04.obj
if errorlevel 1 exit /b 1
SupportStyleCP04.exe
exit /b %errorlevel%
