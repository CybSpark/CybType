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
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4 /LD aux_tsf_inert.cpp /Fe:dist\aux_tsf_inert.dll /link /DEF:aux_tsf_inert.def ole32.lib uuid.lib user32.lib || exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4 aux_tsf_probe.cpp /Fe:dist\aux_tsf_probe.exe /link ole32.lib uuid.lib user32.lib advapi32.lib || exit /b 1
exit /b 0
