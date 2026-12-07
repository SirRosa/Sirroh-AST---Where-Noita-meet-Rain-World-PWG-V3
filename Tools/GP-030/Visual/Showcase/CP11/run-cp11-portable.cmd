@echo off
setlocal
cd /d "D:\0 Sirro\Reports\GP-031-V\Showcase\CP11"
set "TEMP=%CD%"
set "TMP=%TEMP%"
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
python stage_portable.py
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /W4 /I"Include" /I"D:\PWGT\T05A11R01\Stage\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"D:\PWGT\T05A11R01\Stage\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" "ShowcaseFieldTestCP11.cpp" /Fo"ShowcaseFieldTestCP11.obj" /Fe"ShowcaseFieldTestCP11.exe" >"compile.log" 2>&1
if errorlevel 1 (type "compile.log" & exit /b 1)
"ShowcaseFieldTestCP11.exe" >"test.log" 2>&1
set "RESULT=%ERRORLEVEL%"
type "test.log"
exit /b %RESULT%
