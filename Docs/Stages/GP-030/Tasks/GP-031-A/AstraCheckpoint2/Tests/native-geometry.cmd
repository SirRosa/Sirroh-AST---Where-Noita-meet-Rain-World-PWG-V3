@echo off
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" /I"D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" /I"D:\0 Sirro\Reports\GP-030-Astra\Sources\A" NativeGeometryTests.cpp "D:\PWG\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\lib\Win64\box2d.lib" /Fe:NativeGeometryTests.exe /Fo:NativeGeometryTests.obj
if errorlevel 1 exit /b 1
NativeGeometryTests.exe
