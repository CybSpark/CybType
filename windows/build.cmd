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
where cargo >nul 2>nul || exit /b 4
rustc --version || exit /b 4
set "CARGO_TERM_COLOR=never"
set "RUSTFLAGS=-C target-feature=+crt-static"
cargo test --locked --manifest-path ..\rust-core\Cargo.toml --target x86_64-pc-windows-msvc || exit /b 1
cargo rustc --locked --manifest-path ..\rust-core\Cargo.toml --release --target x86_64-pc-windows-msvc --lib -- --print native-static-libs > dist\rust-native-libs.txt 2>&1
if errorlevel 1 (type dist\rust-native-libs.txt & exit /b 1)
type dist\rust-native-libs.txt
set "RUSTLIB=..\rust-core\target\x86_64-pc-windows-msvc\release\cybtype_core.lib"
set "RUST_SYSTEM="
for /f "tokens=1,2,*" %%a in ('findstr /c:"native-static-libs:" dist\rust-native-libs.txt') do if "%%a"=="note:" if "%%b"=="native-static-libs:" set "RUST_SYSTEM=%%c"
if not defined RUST_SYSTEM exit /b 5
if not exist "%RUSTLIB%" exit /b 5
set "FLAGS=/nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4"
if /I "%~1"=="diagnostics" set "FLAGS=%FLAGS% /DCYBTYPE_TEST_DIAGNOSTICS"
cl %FLAGS% rules.cpp rules_test.cpp /Fe:dist\rules_test.exe /link "%RUSTLIB%" %RUST_SYSTEM% || exit /b 1
dist\rules_test.exe || exit /b 1
cl %FLAGS% /LD tsf.cpp rules.cpp personal_config.cpp /Fe:dist\CybTypeTsf.dll /link /DEF:tsf.def "%RUSTLIB%" %RUST_SYSTEM% ole32.lib oleaut32.lib oleacc.lib advapi32.lib user32.lib gdi32.lib shell32.lib uuid.lib || exit /b 1
cl %FLAGS% build_identity_test.cpp /Fe:dist\build_identity_test.exe || exit /b 1
dist\build_identity_test.exe || exit /b 1
cl %FLAGS% control.cpp rules.cpp personal_config.cpp /Fe:dist\CybTypeControl.exe /link "%RUSTLIB%" %RUST_SYSTEM% user32.lib gdi32.lib shell32.lib advapi32.lib ole32.lib uuid.lib /SUBSYSTEM:WINDOWS || exit /b 1
cl %FLAGS% probe.cpp rules.cpp personal_config.cpp /Fe:dist\CybTypeTsfProbe.exe /link "%RUSTLIB%" %RUST_SYSTEM% user32.lib shell32.lib ole32.lib uuid.lib advapi32.lib /SUBSYSTEM:WINDOWS || exit /b 1
cl %FLAGS% com_smoke.cpp /Fe:dist\com_smoke.exe /link ole32.lib oleaut32.lib oleacc.lib uuid.lib advapi32.lib user32.lib || exit /b 1
dist\com_smoke.exe "%CD%\dist\CybTypeTsf.dll" || exit /b 1
dist\com_smoke.exe --system-permission || exit /b 1
cl %FLAGS% installer_check.cpp /Fe:dist\installer_check.exe /link ole32.lib oleaut32.lib uuid.lib user32.lib || exit /b 1
if /I "%~1"=="diagnostics" (
  cl %FLAGS% notepad_acceptance.cpp /Fe:dist\notepad_acceptance.exe /link ole32.lib user32.lib uuid.lib advapi32.lib || exit /b 1
)
exit /b 0
