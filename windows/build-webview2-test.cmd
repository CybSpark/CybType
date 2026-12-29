@echo off
setlocal
cd /d "%~dp0"
if "%~1"=="" exit /b 2
set "SDK=%~f1"
if not defined VSCMD_ARG_TGT_ARCH (
  for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
  if not defined VSROOT exit /b 2
)
if not defined VSCMD_ARG_TGT_ARCH call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b %errorlevel%
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 3
if not exist dist mkdir dist
copy /y "%SDK%\WebView2Loader.dll" dist\WebView2Loader.dll >nul || exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DCYBTYPE_TEST_DIAGNOSTICS /W4 /I"%SDK%" webview2_acceptance.cpp /Fe:dist\webview2_acceptance.exe /link "%SDK%\WebView2Loader.dll.lib" ole32.lib user32.lib uuid.lib shlwapi.lib advapi32.lib || exit /b 1
exit /b 0
