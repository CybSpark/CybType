@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_ARG_TGT_ARCH (
  for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
  if not defined VSROOT exit /b 2
)
if not defined VSCMD_ARG_TGT_ARCH call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b %errorlevel%
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 3
if not exist dist mkdir dist
set "FLAGS=/nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /W4"
if /I "%~1"=="diagnostics" set "FLAGS=%FLAGS% /DCYBTYPE_TEST_DIAGNOSTICS"
cl %FLAGS% rules.cpp rules_test.cpp /Fe:dist\rules_test.exe || exit /b 1
dist\rules_test.exe || exit /b 1
cl %FLAGS% /LD tsf.cpp rules.cpp /Fe:dist\CybTypeTsf.dll /link /DEF:tsf.def ole32.lib oleaut32.lib advapi32.lib user32.lib uuid.lib || exit /b 1
cl %FLAGS% control.cpp /Fe:dist\CybTypeControl.exe /link user32.lib gdi32.lib shell32.lib advapi32.lib /SUBSYSTEM:WINDOWS || exit /b 1
cl %FLAGS% probe.cpp /Fe:dist\CybTypeTsfProbe.exe /link user32.lib ole32.lib uuid.lib /SUBSYSTEM:WINDOWS || exit /b 1
cl %FLAGS% com_smoke.cpp /Fe:dist\com_smoke.exe /link ole32.lib uuid.lib advapi32.lib || exit /b 1
dist\com_smoke.exe "%CD%\dist\CybTypeTsf.dll" || exit /b 1
if /I "%~1"=="diagnostics" (
  cl %FLAGS% notepad_acceptance.cpp /Fe:dist\notepad_acceptance.exe /link ole32.lib user32.lib uuid.lib || exit /b 1
)
exit /b 0
