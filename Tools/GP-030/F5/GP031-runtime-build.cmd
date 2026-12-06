@echo off
setlocal
cd /d "D:\0 Sirro\Reports\GP-031-B"
set TEMP=%CD%\tmp
set TMP=%CD%\tmp
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MD /DNOMINMAX /I candidate\Public /I candidate\Private /I "D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I "D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" /I "D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" /Fo:bin\F5RuntimeTests.obj /Fe:bin\F5RuntimeTests.exe tests\RuntimeTests.cpp "D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\lib\Win64\box2d.lib"
exit /b %errorlevel%
