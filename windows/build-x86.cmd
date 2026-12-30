@echo off
setlocal
cd /d "%~dp0"
rem Build x86 binaries in an independent output directory.
if not defined VSCMD_ARG_TGT_ARCH (
  for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
  if not defined VSROOT exit /b 2
)
if not defined VSCMD_ARG_TGT_ARCH call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64_x86
if errorlevel 1 exit /b %errorlevel%
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x86" (
  echo Use the x86 Native Tools or x64-x86 Cross Tools command prompt.
  exit /b 3
)
where cargo >nul 2>nul || exit /b 4
where rustup >nul 2>nul || exit /b 4
rustc --version || exit /b 4
if not exist dist\x86 mkdir dist\x86 || exit /b 1
set "CARGO_TERM_COLOR=never"
set "RUSTFLAGS=-C target-feature=+crt-static"
set "CARGO_TARGET_DIR=%CD%\..\rust-core\target"
rustup target add i686-pc-windows-msvc || exit /b 4
cargo test --locked --manifest-path ..\rust-core\Cargo.toml --target i686-pc-windows-msvc || exit /b 1
cargo rustc --locked --manifest-path ..\rust-core\Cargo.toml --release --target i686-pc-windows-msvc --lib -- --print native-static-libs > dist\x86\rust-native-libs.txt 2>&1
if errorlevel 1 (type dist\x86\rust-native-libs.txt & exit /b 1)
type dist\x86\rust-native-libs.txt
set "RUSTLIB=%CARGO_TARGET_DIR%\i686-pc-windows-msvc\release\cybtype_core.lib"
set "RUST_SYSTEM="
for /f "tokens=1,2,*" %%a in ('findstr /c:"native-static-libs:" dist\x86\rust-native-libs.txt') do if "%%a"=="note:" if "%%b"=="native-static-libs:" set "RUST_SYSTEM=%%c"
if not defined RUST_SYSTEM exit /b 5
if not exist "%RUSTLIB%" exit /b 5
set "FLAGS=/nologo /std:c++17 /EHsc /utf-8 /O2 /MT /Gd /DUNICODE /D_UNICODE /DNOMINMAX /W4"
if /I "%~1"=="diagnostics" set "FLAGS=%FLAGS% /DCYBTYPE_TEST_DIAGNOSTICS"
rem All C++ object and linker output paths remain isolated from the x64 build.
pushd dist\x86 || exit /b 1
cl %FLAGS% ..\..\rules.cpp ..\..\rules_test.cpp /Fe:rules_test.exe /link /MACHINE:X86 "%RUSTLIB%" %RUST_SYSTEM% || goto :failed
rules_test.exe || goto :failed
cl %FLAGS% /LD ..\..\tsf.cpp ..\..\rules.cpp ..\..\personal_config.cpp /Fe:CybTypeTsf.dll /link /MACHINE:X86 /DEF:..\..\tsf-x86.def "%RUSTLIB%" %RUST_SYSTEM% ole32.lib oleaut32.lib oleacc.lib advapi32.lib user32.lib gdi32.lib shell32.lib uuid.lib || goto :failed
cl %FLAGS% ..\..\control.cpp ..\..\rules.cpp ..\..\personal_config.cpp /Fe:CybTypeControl.exe /link /MACHINE:X86 "%RUSTLIB%" %RUST_SYSTEM% user32.lib gdi32.lib shell32.lib advapi32.lib ole32.lib uuid.lib /SUBSYSTEM:WINDOWS || goto :failed
cl %FLAGS% ..\..\probe.cpp ..\..\rules.cpp ..\..\personal_config.cpp /Fe:CybTypeTsfProbe.exe /link /MACHINE:X86 "%RUSTLIB%" %RUST_SYSTEM% user32.lib shell32.lib ole32.lib uuid.lib advapi32.lib /SUBSYSTEM:WINDOWS || goto :failed
cl %FLAGS% ..\..\com_smoke.cpp /Fe:com_smoke.exe /link /MACHINE:X86 ole32.lib oleaut32.lib oleacc.lib uuid.lib advapi32.lib user32.lib || goto :failed
com_smoke.exe "%CD%\CybTypeTsf.dll" || goto :failed
com_smoke.exe --system-permission || goto :failed
cl %FLAGS% ..\..\installer_check.cpp /Fe:installer_check.exe /link /MACHINE:X86 ole32.lib oleaut32.lib uuid.lib user32.lib || goto :failed
popd
exit /b 0
:failed
popd
exit /b 1
