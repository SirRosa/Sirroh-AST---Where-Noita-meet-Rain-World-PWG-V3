@echo off
call "D:/Sirro/Programy/VS/VC/Auxiliary/Build/vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Public" /I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Private" /I"D:/PWG/Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include" "D:/0 Sirro/Reports/GP-040-A/CP118-staged/CP118-VaultFloor.cpp" "D:/PWG/Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/lib/Win64/box2d.lib" /Fo:"D:/0 Sirro/Reports/GP-040-A/CP118-staged/CP118-VaultFloor.obj" /Fe:"D:/0 Sirro/Reports/GP-040-A/CP118-staged/CP118-VaultFloor.exe"
if errorlevel 1 exit /b %errorlevel%
"D:/0 Sirro/Reports/GP-040-A/CP118-staged/CP118-VaultFloor.exe"
exit /b %errorlevel%
