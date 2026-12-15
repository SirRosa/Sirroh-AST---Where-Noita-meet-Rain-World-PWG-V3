@echo off
setlocal
for %%P in ("%~dp0..\..") do set "PROJECT=%%~fP"
set "OUT=%PROJECT%\Docs\Backups\GP050-MAIN14-CP234-Authority"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%V"
if not defined VS exit /b 2
call "%VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 2
set "PRIVATE=%PROJECT%\Plugins\AST_PWGv3\Source\AST_PWGv3\Private"
cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /DPWG_GP050_PORTABLE_TEST=1 /I"%PRIVATE%" /I"%PROJECT%\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"%PROJECT%\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" /Fo"%OUT%\\" /Fe"%OUT%\CP234OperatorAuthorityDeltaTests.exe" "%~dp0CP234OperatorAuthorityDeltaTests.cpp" "%PRIVATE%\Physics2D\GP020Terrain\Operator\OperatorLocalConsentWin32.cpp" /link Advapi32.lib RuntimeObject.lib Wtsapi32.lib User32.lib
exit /b %errorlevel%
