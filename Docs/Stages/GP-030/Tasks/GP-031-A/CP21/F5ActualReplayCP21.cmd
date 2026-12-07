@echo off
cd /d "%~dp0"
if not exist temp mkdir temp
set TEMP=%CD%\temp
set TMP=%TEMP%
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /DCP21_BUDGET /EHsc /MD /W4 /WX /O2 /I"..\src\Public" /I"..\src\Private" /I"D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" F5ActualReplayCP21.cpp "D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\lib\Win64\box2d.lib" /Fe:F5ActualReplayCP21.exe /Fo:F5ActualReplayCP21.obj
exit /b %errorlevel%
