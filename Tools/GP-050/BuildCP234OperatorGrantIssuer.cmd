@echo off
setlocal
for %%P in ("%~dp0..\..") do set "PROJECT=%%~fP"
set "OUT=%PROJECT%\Docs\Backups\GP050-MAIN14-CP234-Issuer"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%OUT%" exit /b 2
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 2
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%V"
if not defined VS exit /b 2
call "%VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 2
cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /I"%PROJECT%\Plugins\AST_PWGv3\Source\AST_PWGv3\Private" /I"%PROJECT%\Plugins\AST_PWGv3\Source\AST_PWGv3\Public" /I"%PROJECT%\Plugins\AST_PWGv3\Source\ThirdParty\Box2D-3.2.0\include" /Fo"%OUT%\CP234OperatorGrantIssuer.obj" /Fe"%OUT%\CP234OperatorGrantIssuer.exe" "%~dp0CP234OperatorGrantIssuer.cpp" /link Advapi32.lib
exit /b %errorlevel%
