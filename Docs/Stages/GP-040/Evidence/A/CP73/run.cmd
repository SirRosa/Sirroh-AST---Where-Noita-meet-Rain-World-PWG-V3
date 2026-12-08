@echo off
call "D:/Sirro/Programy/VS/VC/Auxiliary/Build/vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"D:/0 Sirro/Reports/GP-040-A/CP72-staged/Public" /I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Public" /I"D:/0 Sirro/Reports/GP-040-A/CP73-staged/Private" /I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Private" /I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain" /I"D:/PWG/Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include" "D:/0 Sirro/Reports/GP-040-A/CP73-transfer-offline/ContinuationTests.cpp" "D:/PWG/Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/lib/Win64/box2d.lib" /Fo:"D:/0 Sirro/Reports/GP-040-A/CP73-transfer-offline/ContinuationTests.obj" /Fe:"D:/0 Sirro/Reports/GP-040-A/CP73-transfer-offline/ContinuationTests.exe"
if errorlevel 1 exit /b %errorlevel%
"D:/0 Sirro/Reports/GP-040-A/CP73-transfer-offline/ContinuationTests.exe"
exit /b %errorlevel%