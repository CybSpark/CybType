# CybType x86 Windows developer preview

This separate 32-bit build targets x86 applications, including WOW64 x86 processes on x64 Windows. It does **not** make an x64 application's in-process TSF service 32-bit. The x64 build remains separate. These unsigned builds are development candidates, not an installer or production software.

## Build and verification

On an x64 Windows development host with MSVC and the Windows SDK installed, use the x86 Native Tools or x64-to-x86 Cross Tools command prompt and run `windows\build-x86.cmd`. Rust stable 1.85+ is required; the script adds `i686-pc-windows-msvc`, compiles and tests the Rust library, checks the C++ rule adapter, and runs an x86 COM loader smoke. It links the C ABI with `/Gd` and statically links the CRT. The independent output is `windows\dist\x86`.

The hosted x86 workflow also checks the PE architecture, registers and activates the x86 COM class in a disposable Windows CI runner, removes it, and produces a package with SHA-256 checksums. These checks do **not** prove interactive correction, 32-bit Word compatibility, modern Notepad compatibility, Windows on ARM, or operation on a native 32-bit OS.

## Test registration only in a disposable VM

Verify the SHA-256 manifest and place the whole package in a new administrator-owned directory, e.g. `C:\Program Files (x86)\CybSpark\CybTypePreview`. Do not register a DLL from a user-writable directory and do not bypass OS safeguards. From an elevated **64-bit** command prompt on x64 Windows, explicitly select the 32-bit registrar:

```cmd
"%SystemRoot%\SysWOW64\regsvr32.exe" "C:\Program Files (x86)\CybSpark\CybTypePreview\CybTypeTsf.dll"
```

On native x86 Windows the corresponding 32-bit tool is `%SystemRoot%\System32\regsvr32.exe` (native x86 OS support is not established by this workflow). Never use the x64 registrar for the x86 DLL. Windows separates the COM CLSID registry views; however TSF input profile/category state and the session consent/control objects may be shared across architectures. This build has **not** established simultaneous x86/x64 registration, profile coexistence or mixed-architecture uninstallation. Do not register both builds in the same VM before that separate end-to-end test. Use one matching build and one control panel. Do not change the default keyboard. Explicitly pause and select a standard keyboard before removal, then remove with the **same** registrar using `/u`.

Use synthetic input only. Native acceptance tests must establish correct behavior for the target 32-bit application, opt-in and off-by-default state, protected/password field pass-through, safe undo and normal keyboard operation after removal. Refer to the source repository's `windows/README.md` for the general preview's constraints. Do not install on a work PC.

References: [MSVC 32-bit export name aliasing](https://learn.microsoft.com/en-us/cpp/build/calling-dll-functions-from-visual-basic-applications), [Windows registry redirection](https://learn.microsoft.com/en-us/windows/win32/winprog64/registry-redirector), [Windows file-system redirection](https://learn.microsoft.com/en-us/windows/win32/winprog64/file-system-redirector), [Rust Windows MSVC target](https://doc.rust-lang.org/stable/rustc/platform-support/windows-msvc.html).
