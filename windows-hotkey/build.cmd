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
set "RUSTFLAGS=-C target-feature=+crt-static"
set "CARGO_TERM_COLOR=never"
cargo rustc --locked --manifest-path ..\rust-core\Cargo.toml --release --target x86_64-pc-windows-msvc --lib -- --print native-static-libs > dist\rust-native-libs.txt 2>&1
if errorlevel 1 (type dist\rust-native-libs.txt & exit /b 1)
set "RUSTLIB=..\rust-core\target\x86_64-pc-windows-msvc\release\cybtype_core.lib"
set "RUST_SYSTEM="
for /f "tokens=1,2,*" %%a in ('findstr /c:"native-static-libs:" dist\rust-native-libs.txt') do if "%%a"=="note:" if "%%b"=="native-static-libs:" set "RUST_SYSTEM=%%c"
if not defined RUST_SYSTEM exit /b 5
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4 main.cpp fragment.cpp ..\windows\rules.cpp /Fe:dist\CybTypeHotkey.exe /link /SUBSYSTEM:WINDOWS "%RUSTLIB%" %RUST_SYSTEM% user32.lib gdi32.lib shell32.lib || exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4 /DCYBTYPE_HOTKEY_TEST main.cpp fragment.cpp ..\windows\rules.cpp /Fe:dist\hotkey_tests.exe /link /SUBSYSTEM:CONSOLE "%RUSTLIB%" %RUST_SYSTEM% user32.lib gdi32.lib shell32.lib || exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4 profiles.cpp /Fe:dist\CybTypeProfiles.exe /link ole32.lib uuid.lib user32.lib || exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /W4 /DCYBTYPE_PROFILE_TEST profiles.cpp /Fe:dist\profiles_tests.exe /link ole32.lib uuid.lib user32.lib || exit /b 1
exit /b 0
