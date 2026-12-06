@echo off
setlocal
cd /d "D:\0 Sirro\Reports\GP-031-V\Showcase"
set "TEMP=%CD%\Evidence"
set "TMP=%TEMP%"
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /W4 /I"Source" /I"D:\PWG\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" "Tools\ShowcaseFieldTest.cpp" /Fo"Evidence\ShowcaseFieldTest.obj" /Fe"Evidence\ShowcaseFieldTest.exe" >"Evidence\compile.log" 2>&1
if errorlevel 1 (type "Evidence\compile.log" & exit /b 1)
"Evidence\ShowcaseFieldTest.exe" >"Evidence\test.log" 2>&1
set "RESULT=%ERRORLEVEL%"
type "Evidence\test.log"
exit /b %RESULT%
