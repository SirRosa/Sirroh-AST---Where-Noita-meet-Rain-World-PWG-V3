@echo off
cd /d "%~dp0"
if not exist temp mkdir temp
set TEMP=%CD%\temp
set TMP=%TEMP%
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"..\src\Public" /I"..\src\Private" /I"D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" F6AccountingCP06.cpp "D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\lib\Win64\box2d.lib" /Fe:F6AccountingCP06.exe /Fo:F6AccountingCP06.obj
if errorlevel 1 exit /b 1
F6AccountingCP06.exe
exit /b %errorlevel%
