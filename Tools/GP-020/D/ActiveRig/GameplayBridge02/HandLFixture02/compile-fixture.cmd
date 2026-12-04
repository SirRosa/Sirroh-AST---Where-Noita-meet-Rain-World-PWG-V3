@echo off
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44 -winsdk=10.0.22621.0
if errorlevel 1 exit /b 1
"D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\cl.exe" /nologo /std:c++20 /EHsc /MD /fp:precise /O2 /I"D:\PWGT\RIG-CP45-SP-ADMISSION-NATIVE-31\Stage\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" fixture.cpp /Fe:fixture.exe /link "D:\PWGT\RIG-CP45-SP-ADMISSION-NATIVE-31\Stage\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\lib\Win64\box2d.lib"
exit /b %errorlevel%
