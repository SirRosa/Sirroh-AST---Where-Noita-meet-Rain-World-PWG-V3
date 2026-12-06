@echo off
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /W4 /WX /O2 /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" TransportTests.cpp /Fe:TransportTests.exe /Fo:TransportTests.obj
if errorlevel 1 exit /b 1
TransportTests.exe
