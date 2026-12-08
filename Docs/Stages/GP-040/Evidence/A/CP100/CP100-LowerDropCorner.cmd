@echo off
call "D:/Sirro/Programy/VS/VC/Auxiliary/Build/vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++20 /EHsc /MD /W4 /WX /O2 /I"D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Public" "D:/0 Sirro/Reports/GP-040-A/CP100-LowerDropCorner.cpp" /Fo:"D:/0 Sirro/Reports/GP-040-A/CP100-LowerDropCorner.obj" /Fe:"D:/0 Sirro/Reports/GP-040-A/CP100-LowerDropCorner.exe"
if errorlevel 1 exit /b %errorlevel%
"D:/0 Sirro/Reports/GP-040-A/CP100-LowerDropCorner.exe"
exit /b %errorlevel%
