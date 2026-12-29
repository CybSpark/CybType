; CybType developer preview: one x64 Windows installer, both TSF bitnesses.
; Inno Setup 6.7+; inputs are the repo's previously built DLLs and panel.
#define PreviewVersion "0.2.2-preview"
#ifndef BuildId
  #error "BuildId required (unique CI run and attempt)"
#endif
#define PreviewDir "CybTypePreview-" + BuildId
#define ClsidKey "Software\Classes\CLSID\{{8e0358c4-5979-46f1-b021-0e4822151071}"
[Setup]
AppId={{B1E4D698-D963-4712-9A7C-6F478214CF4D}
AppName=CybType (Developer Preview)
AppVersion={#PreviewVersion}
AppVerName=CybType {#PreviewVersion} (build {#BuildId})
AppPublisher=CybSpark
AppPublisherURL=https://github.com/CybSpark/CybType
DefaultDirName={autopf}\CybSpark\{#PreviewDir}
DefaultGroupName=CybType Preview
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
UsePreviousGroup=no
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
PrivilegesRequired=admin
MinVersion=10.0.17763
OutputDir=output
OutputBaseFilename=CybType-Windows-x64-x86-Preview-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\x64\CybTypeControl.exe
UninstallDisplayName=CybType (Developer Preview)
CloseApplications=no
RestartApplications=no
RestartIfNeededByRun=no
LicenseFile=..\LICENSE
InfoBeforeFile=INSTALL-NOTICE.txt

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Files]
; Register profiles exactly once, in the native 64-bit view.
; Inno logs the self-registration for rollback/removal; the x86 DLL
; is not self-registered a second time (the TSF profiles are shared).
Source: "..\windows\dist\CybTypeTsf.dll"; DestDir: "{app}\x64"; Flags: ignoreversion regserver 64bit uninsrestartdelete
Source: "..\windows\dist\CybTypeControl.exe"; DestDir: "{app}\x64"; Flags: ignoreversion
Source: "..\windows\dist\CybTypeTsfProbe.exe"; DestDir: "{app}\x64"; Flags: ignoreversion
Source: "..\CybType.html"; DestDir: "{app}\x64"; Flags: ignoreversion
Source: "..\windows\dist\x86\CybTypeTsf.dll"; DestDir: "{app}\x86"; Flags: ignoreversion uninsrestartdelete
Source: "..\windows\dist\x86\CybTypeTsfProbe.exe"; DestDir: "{app}\x86"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\windows\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\windows\README-x86.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\windows\WORD-ACCEPTANCE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\windows\CHATGPT-ACCEPTANCE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\windows\COMPATIBILITY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\data\README.md"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\CC-BY-SA-4.0.txt"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\frequency-layout.tsv"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\frequency-transpositions.tsv"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\frequency-repeats.tsv"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\frequency-splits.tsv"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\frequency-missing.tsv"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "..\data\frequency-insertions.tsv"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "INSTALL-NOTICE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "rust-notices\*"; DestDir: "{app}\rust-notices"; Flags: ignoreversion recursesubdirs createallsubdirs

[Registry]
; Exact owned CLSID in the 32-bit registry view. No other COM keys changed.
Root: HKLM32; Subkey: "{#ClsidKey}"; ValueType: string; ValueName: ""; ValueData: "CybType Text Service (Preview)"; Flags: uninsdeletekey
Root: HKLM32; Subkey: "{#ClsidKey}\InprocServer32"; ValueType: string; ValueName: ""; ValueData: "{app}\x86\CybTypeTsf.dll"
Root: HKLM32; Subkey: "{#ClsidKey}\InprocServer32"; ValueType: string; ValueName: "ThreadingModel"; ValueData: "Apartment"

[Icons]
Name: "{group}\CybType Control Panel"; Filename: "{app}\x64\CybTypeControl.exe"
Name: "{group}\Uninstall CybType Preview"; Filename: "{uninstallexe}"

[Code]
const
  ClsidRegistry = 'Software\Classes\CLSID\{8e0358c4-5979-46f1-b021-0e4822151071}';
  UninstallRegistry = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{B1E4D698-D963-4712-9A7C-6F478214CF4D}_is1';
  ControlEvent = 'Local\CybSpark.CybType.PermitPreview.v2';
  LegacyControlEvent = 'Local\CybSpark.CybType.PermitPreview.v1';
  ReparsePoint = $400;
  NoAttributes = $FFFFFFFF;

function OpenEventW(Access: Cardinal; Inherit: Boolean; Name: string): THandle;
  external 'OpenEventW@kernel32.dll stdcall';
function CloseHandle(Handle: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';
function GetFileAttributesW(Path: string): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';

procedure ErrorNotice(const MessageText: string);
begin
  SuppressibleMsgBox(MessageText, mbError, MB_OK, IDOK);
end;

function PanelOpen: Boolean;
var H: THandle;
begin
  H := OpenEventW($00100000, False, ControlEvent);
  if H = 0 then H := OpenEventW($00100000, False, LegacyControlEvent);
  Result := H <> 0;
  if Result then CloseHandle(H);
end;

function ExistingRegistration: Boolean;
begin
  Result := RegKeyExists(HKLM64, ClsidRegistry) or
            RegKeyExists(HKLM32, ClsidRegistry) or
            RegKeyExists(HKCU64, ClsidRegistry) or
            RegKeyExists(HKCU32, ClsidRegistry);
end;

function IsReparse(const Path: string): Boolean;
var A: Cardinal;
begin
  A := GetFileAttributesW(Path);
  Result := (A <> NoAttributes) and ((A and ReparsePoint) <> 0);
end;

// The same deterministic code is compiled into both setup and uninstall.
#include "security-acl.inc"

// Use a fixed Windows system executable and deterministic encoded static
// source to avoid shell quoting ambiguity; no execution-policy override.
// This also verifies uninstall without executing an app-directory binary.
function SetEnvironmentVariableW(Name: string; Value: string): Boolean;
  external 'SetEnvironmentVariableW@kernel32.dll stdcall';

function SecureObject(const Path: string; IsFile: Boolean): Boolean;
var Previous, PreviousKind, Kind: string; ExitCode: Integer;
begin
  Result := False;
  if (IsFile and not FileExists(Path)) or
     (not IsFile and not DirExists(Path)) or IsReparse(Path) then begin
    Log('ACL verification rejected a missing or reparse filesystem object.');
    Exit;
  end;
  Previous := GetEnv('CYBTYPE_VERIFY_ACL_PATH');
  PreviousKind := GetEnv('CYBTYPE_VERIFY_ACL_KIND');
  if IsFile then Kind := 'file' else Kind := 'directory';
  if not SetEnvironmentVariableW('CYBTYPE_VERIFY_ACL_KIND', Kind) then Exit;
  if not SetEnvironmentVariableW('CYBTYPE_VERIFY_ACL_PATH', Path) then begin
    Log('ACL verification cannot set the child process input.');
    SetEnvironmentVariableW('CYBTYPE_VERIFY_ACL_KIND', PreviousKind);
    Exit;
  end;
  try
    if Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
      '-NoLogo -NoProfile -NonInteractive -EncodedCommand ' + AclEncodedCommand, '', SW_HIDE, ewWaitUntilTerminated, ExitCode) then begin
      Log(Format('ACL verifier exit code: %d', [ExitCode]));
      Result := ExitCode = 0;
    end else Log(Format('ACL verifier launch failure: %d', [ExitCode]));
  finally
    SetEnvironmentVariableW('CYBTYPE_VERIFY_ACL_PATH', Previous);
    SetEnvironmentVariableW('CYBTYPE_VERIFY_ACL_KIND', PreviousKind);
  end;
end;

function SecureDirectory(const Path: string): Boolean;
begin
  Result := SecureObject(Path, False);
end;

function ValidBuildIdValue(const Value: string): Boolean;
var I, Separators, Digits: Integer;
begin
  Result := False;
  if (Length(Value) < 5) or (Length(Value) > 40) then Exit;
  Separators := 0;
  Digits := 0;
  for I := 1 to Length(Value) do begin
    if (Value[I] >= '0') and (Value[I] <= '9') then Digits := Digits + 1
    else if (Value[I] = '-') and (Digits > 0) then begin
      Separators := Separators + 1;
      Digits := 0;
    end else Exit;
  end;
  Result := (Separators = 2) and (Digits > 0);
end;

function ValidBuildId: Boolean;
begin
  Result := ValidBuildIdValue('{#BuildId}');
end;

function OwnedPath(Root: Integer; const Expected: string): Boolean;
var Registered: string;
begin
  Result := RegQueryStringValue(Root, ClsidRegistry + '\InprocServer32', '', Registered) and
            (CompareText(Registered, Expected) = 0);
end;

// Do not execute an arbitrary registry command. Only accept the exact previous
// protected CI build, with both machine registrations and standard uninstaller.
function TrustedPreviousBuild(var Old: string): Boolean;
var Registered, Prefix, Name, OldId, Location, Command, Uninstaller: string;
begin
  Result := False;
  Old := '';
  if RegKeyExists(HKCU64, ClsidRegistry) or RegKeyExists(HKCU32, ClsidRegistry) then Exit;
  if not RegQueryStringValue(HKLM64, ClsidRegistry + '\InprocServer32', '', Registered) then Exit;
  Old := ExtractFileDir(ExtractFileDir(Registered));
  Prefix := 'CybTypePreview-';
  Name := ExtractFileName(Old);
  if CompareText(Copy(Name, 1, Length(Prefix)), Prefix) <> 0 then Exit;
  OldId := Copy(Name, Length(Prefix) + 1, Length(Name));
  if not ValidBuildIdValue(OldId) or (OldId = '{#BuildId}') then Exit;
  if CompareText(Old, ExpandConstant('{autopf}\CybSpark\') + Prefix + OldId) <> 0 then Exit;
  if not OwnedPath(HKLM64, Old + '\x64\CybTypeTsf.dll') or
     not OwnedPath(HKLM32, Old + '\x86\CybTypeTsf.dll') then Exit;
  if not RegQueryStringValue(HKLM64, UninstallRegistry, 'InstallLocation', Location) or
     (CompareText(RemoveBackslashUnlessRoot(Location), Old) <> 0) then Exit;
  Uninstaller := Old + '\unins000.exe';
  if not RegQueryStringValue(HKLM64, UninstallRegistry, 'UninstallString', Command) or
     (CompareText(Command, '"' + Uninstaller + '"') <> 0) then Exit;
  if not SecureDirectory(ExpandConstant('{autopf}')) or
     not SecureDirectory(ExpandConstant('{autopf}\CybSpark')) or
     not SecureDirectory(Old) or
     not SecureDirectory(Old + '\x64') or
     not SecureDirectory(Old + '\x86') or
     not SecureObject(Uninstaller, True) or
     not SecureObject(Old + '\unins000.dat', True) or
     not SecureObject(Old + '\x64\CybTypeTsf.dll', True) or
     not SecureObject(Old + '\x86\CybTypeTsf.dll', True) then Exit;
  Result := True;
end;

// Existing preview's own uninstaller applies its ownership checks and removes
// registrations. A locked old DLL is not reused or overwritten. Wait for the
// *second* Inno process and its exact, protected log to finish; never clear
// Windows pending operations. If removal fails, no new registration is made.
function ReplacePreviousBuild: string;
var Old, LogPath: string; Output: AnsiString; ExitCode, I: Integer;
begin
  Result := 'Existing installation could not be verified. No update was attempted.';
  if PanelOpen or not TrustedPreviousBuild(Old) then Exit;
  LogPath := Old + '\CybTypeUpgrade-{#BuildId}.log';
  if FileExists(LogPath) or DirExists(LogPath) or IsReparse(LogPath) then Exit;
  Result := 'Previous CybType removal did not complete. Update stopped; no new registration was made.';
  if not Exec(Old + '\unins000.exe',
    '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG="' + LogPath + '"',
    ExpandConstant('{sys}'), SW_HIDE, ewWaitUntilTerminated, ExitCode) or (ExitCode <> 0) then Exit;
  for I := 1 to 120 do begin
    if LoadStringFromFile(LogPath, Output) and
       (Pos('Uninstallation process succeeded.', Output) > 0) and
       (Pos('Log closed.', Output) > 0) and
       not ExistingRegistration and not RegKeyExists(HKLM64, UninstallRegistry) then begin
      Log('Verified previous build removal completed.');
      DeleteFile(LogPath);
      Result := '';
      Exit;
    end;
    Sleep(250);
  end;
end;

function InitializeSetup: Boolean;
var Old: string;
begin
  Result := False;
  if not ValidBuildId then begin
    ErrorNotice('Invalid build identity. Use the verified CI package.');
    Exit;
  end;
  if PanelOpen then begin
    ErrorNotice('Close the CybType panel and select a standard keyboard before installing.');
    Exit;
  end;
  if DirExists(ExpandConstant('{autopf}\CybSpark\{#PreviewDir}')) or
     FileExists(ExpandConstant('{autopf}\CybSpark\{#PreviewDir}')) then begin
    ErrorNotice('This build directory already exists. Choose a different verified build.');
    Exit;
  end;
  if ExistingRegistration or RegKeyExists(HKLM64, UninstallRegistry) then begin
    if not TrustedPreviousBuild(Old) then begin
      ErrorNotice('An unverified or identical CybType installation exists. Update refused without changes.');
      Exit;
    end;
  end;
  Result := True;
end;

function PrepareToInstall(var NeedsRestart: Boolean): string;
var Expected, Parent: string;
begin
  Result := '';
  Expected := ExpandConstant('{autopf}\CybSpark\{#PreviewDir}');
  Parent := ExpandConstant('{autopf}\CybSpark');
  if CompareText(ExpandConstant('{app}'), Expected) <> 0 then begin
    Result := 'Installation must use the protected default Program Files directory.';
    Exit;
  end;
  if IsReparse(ExpandConstant('{autopf}')) or IsReparse(Parent) or IsReparse(Expected) then begin
    Result := 'Reparse-point installation directories are not supported.';
    Exit;
  end;
  if not SecureDirectory(ExpandConstant('{autopf}')) or
     (DirExists(Parent) and not SecureDirectory(Parent)) or FileExists(Parent) then begin
    Result := 'Program Files or the CybSpark parent does not have a verified administrator-controlled owner and ACL.';
    Exit;
  end;
  if DirExists(Expected) or FileExists(Expected) then begin
    Result := 'This build directory already exists. Use a newer build, or restart Windows to finish removal of this exact build.';
    Exit;
  end;
  if PanelOpen then begin
    Result := 'The control panel is open. Close it and select a standard keyboard first.';
    Exit;
  end;
  if ExistingRegistration or RegKeyExists(HKLM64, UninstallRegistry) then begin
    Result := ReplacePreviousBuild;
    if Result <> '' then Exit;
  end;
  if ExistingRegistration or RegKeyExists(HKLM64, UninstallRegistry) or PanelOpen then
    Result := 'A conflicting installation, registration or running control panel appeared. Setup must stop.';
end;

function InitializeUninstall: Boolean;
begin
  Result := False;
  if PanelOpen then begin
    ErrorNotice('Close the CybType control panel and select a standard keyboard before uninstalling.');
    Exit;
  end;
  if RegKeyExists(HKCU64, ClsidRegistry) or RegKeyExists(HKCU32, ClsidRegistry) then begin
    ErrorNotice('A per-user CybType COM registration exists. Remove the conflicting manual preview first.');
    Exit;
  end;
  if not OwnedPath(HKLM64, ExpandConstant('{app}\x64\CybTypeTsf.dll')) or
     not OwnedPath(HKLM32, ExpandConstant('{app}\x86\CybTypeTsf.dll')) then begin
    ErrorNotice('Registered components differ from this installation. No registry keys or files were removed.');
    Exit;
  end;
  if not SecureDirectory(ExpandConstant('{autopf}')) or
     not SecureDirectory(ExpandConstant('{autopf}\CybSpark')) or
     not SecureDirectory(ExpandConstant('{app}')) or
     not SecureDirectory(ExpandConstant('{app}\x64')) or
     not SecureDirectory(ExpandConstant('{app}\x86')) or
     IsReparse(ExpandConstant('{app}\x64\CybTypeTsf.dll')) or
     IsReparse(ExpandConstant('{app}\x86\CybTypeTsf.dll')) then begin
    ErrorNotice('An unexpected directory ACL or link was detected. Uninstall stopped without changes.');
    Exit;
  end;
  Result := True;
end;
