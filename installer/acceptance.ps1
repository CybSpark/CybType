param([Parameter(Mandatory=$true)][string]$SetupPath,
      [Parameter(Mandatory=$true)][string]$BuildId,
      [Parameter(Mandatory=$true)][string]$NextSetupPath,
      [Parameter(Mandatory=$true)][string]$NextBuildId)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'CI-only acceptance; not for a normal computer.' }
$SetupPath = (Resolve-Path -LiteralPath $SetupPath).Path
if($BuildId -notmatch '^[0-9]+-[0-9]+-[0-9]+$' -or $NextBuildId -notmatch '^[0-9]+-[0-9]+-[0-9]+$' -or $BuildId -eq $NextBuildId){throw 'Distinct numeric build identities required.'}
$NextSetupPath=(Resolve-Path -LiteralPath $NextSetupPath).Path
$base = Join-Path $env:ProgramFiles "CybSpark\CybTypePreview-$BuildId"
$nextBase = Join-Path $env:ProgramFiles "CybSpark\CybTypePreview-$NextBuildId"
$locks = @()
$oldBase = $base
$key = 'SOFTWARE\Classes\CLSID\{8e0358c4-5979-46f1-b021-0e4822151071}'
$check64 = (Resolve-Path windows/dist/installer_check.exe).Path
$check32 = (Resolve-Path windows/dist/x86/installer_check.exe).Path
$rawProbe = (Resolve-Path windows/dist/CybTypeTsfProbe.exe).Path
$logs = Join-Path (Get-Location) 'installer-results'
New-Item -ItemType Directory -Force $logs | Out-Null
Start-Transcript -Path (Join-Path $logs 'acceptance.txt') -Force
$installed = $false
$personal = $null
$personalHash = $null

function Open-Machine([Microsoft.Win32.RegistryView]$View) {
    return [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,$View)
}
function Test-SecureDirectory([string]$Path) {
    # Match the exact static encoded command embedded into setup. CI prints
    # the normalized denial reason; never mutate system or existing ACLs.
    $scriptText = [System.IO.File]::ReadAllText((Resolve-Path 'installer/security-acl.ps1').Path).Replace("`r`n","`n")
    $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($scriptText))
    $inc=[System.IO.File]::ReadAllText((Resolve-Path 'installer/security-acl.inc').Path)
    $embedded = -join ([regex]::Matches($inc,"'([A-Za-z0-9+/=]+)'") | ForEach-Object {$_.Groups[1].Value})
    if($embedded -ne $encoded){throw 'Embedded installer ACL verifier differs from reviewed source.'}
    $oldPath=$env:CYBTYPE_VERIFY_ACL_PATH;$oldDiag=$env:CYBTYPE_ACL_DIAGNOSTICS
    try {
        $env:CYBTYPE_VERIFY_ACL_PATH=$Path;$env:CYBTYPE_ACL_DIAGNOSTICS='1'
        $powershell=Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
        & $powershell -NoLogo -NoProfile -NonInteractive -EncodedCommand $encoded | ForEach-Object {Write-Host $_}
        return $LASTEXITCODE
    } finally {$env:CYBTYPE_VERIFY_ACL_PATH=$oldPath;$env:CYBTYPE_ACL_DIAGNOSTICS=$oldDiag}
}
function Read-Registration([Microsoft.Win32.RegistryView]$View) {
    $b = Open-Machine $View
    try {
        $k = $b.OpenSubKey("$key\InprocServer32")
        if (!$k) { return $null }
        try { return @{ Path=$k.GetValue(''); Threading=$k.GetValue('ThreadingModel') } } finally { $k.Dispose() }
    } finally { $b.Dispose() }
}
function Assert-Clean {
    foreach ($v in 'Registry64','Registry32') {
        $b=Open-Machine $v
        try {
            $k=$b.OpenSubKey($key)
            if($k) { $k.Dispose(); throw "Owned CLSID already exists in $v." }
        } finally { $b.Dispose() }
    }
    if(Test-Path -LiteralPath $base){throw 'Expected fresh protected installer directory, existing directory not touched.'}
}
function Run-Process([string]$Exe,[string[]]$Arguments,[int]$TimeoutMs=90000) {
    $p=Start-Process -FilePath $Exe -ArgumentList $Arguments -PassThru
    if (!$p.WaitForExit($TimeoutMs)) { $p.Kill(); throw "Timed out: $Exe" }
    return $p.ExitCode
}
function Require-Exit([string]$Exe,[string[]]$Arguments,[int]$TimeoutMs=90000) {
    $code=Run-Process $Exe $Arguments $TimeoutMs
    if($code -ne 0){throw "Unexpected exit $code from $Exe"}
}
function Test-Registered {
    foreach($doc in 'WORD-ACCEPTANCE.md','CHATGPT-ACCEPTANCE.md','COMPATIBILITY.md'){
        $source=Join-Path 'windows' $doc
        $installedDoc=Join-Path $base $doc
        if(!(Test-Path -LiteralPath $installedDoc -PathType Leaf) -or
           (Get-FileHash -LiteralPath $installedDoc -Algorithm SHA256).Hash -ne
           (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash){
            throw "Missing or mismatched installed acceptance documentation: $doc"
        }
    }
    Write-Host 'PASS: installed acceptance and compatibility instructions match source.'
    foreach($name in 'README.md','CC-BY-SA-4.0.txt','frequency-layout.tsv','frequency-transpositions.tsv','frequency-repeats.tsv','frequency-splits.tsv','frequency-missing.tsv','frequency-insertions.tsv'){
        $source=Join-Path 'data' $name
        $installedData=Join-Path $base "data\$name"
        if(!(Test-Path -LiteralPath $installedData -PathType Leaf) -or
           (Get-FileHash -LiteralPath $installedData -Algorithm SHA256).Hash -ne
           (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash){
            throw "Missing or mismatched installed licensed data: $name"
        }
    }
    Write-Host 'PASS: independent data, attribution and CC BY-SA license match source.'

    foreach($arch in @('x64','x86')) {
        $view=if($arch -eq 'x64'){'Registry64'}else{'Registry32'}
        $entry=Read-Registration $view
        $expected=Join-Path $base "$arch\CybTypeTsf.dll"
        if(!$entry -or $entry.Path -ne $expected -or $entry.Threading -ne 'Apartment' -or !(Test-Path -LiteralPath $expected)){
            throw "Incorrect $arch COM registration."
        }
        Write-Host "PASS: $arch registry view points to own installed DLL."
    }
    & $check64 --registered
    if($LASTEXITCODE -ne 0){throw 'x64 registered class/profile check failed.'}
    & $check32 --registered
    if($LASTEXITCODE -ne 0){throw 'x86 registered class/profile check failed.'}
}
# Verify the actual installed panel advertises the correct build before and
# after the one-step update, not merely that the registry points to it.
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CybTypeBuildPanelTest {
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd,out uint pid);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
 [DllImport("user32.dll")] public static extern IntPtr SendMessageTimeout(IntPtr hwnd,uint msg,UIntPtr wp,IntPtr lp,uint flags,uint timeout,out UIntPtr result);
}
'@
function Assert-PanelBuildIdentity([string]$Expected) {
    $panel=Join-Path $base 'x64\CybTypeControl.exe'
    $p=Start-Process -FilePath $panel -PassThru
    try {
        $owned=[IntPtr]::Zero
        for($i=0;$i -lt 50;$i++){
            $p.Refresh()
            if($p.HasExited){throw 'Installed panel exited before identity check.'}
            $h=$p.MainWindowHandle;$owner=[uint32]0
            if($h -ne [IntPtr]::Zero -and [CybTypeBuildPanelTest]::IsWindowVisible($h) -and
               [CybTypeBuildPanelTest]::GetWindowThreadProcessId($h,[ref]$owner) -ne 0 -and $owner -eq $p.Id){
                $owned=$h;break
            }
            Start-Sleep -Milliseconds 100
        }
        if($owned -eq [IntPtr]::Zero -or $p.MainWindowTitle -cne "CybType — сборка $Expected"){
            throw 'Installed panel build identity did not match the exact setup build.'
        }
        $reply=[UIntPtr]::Zero
        if([CybTypeBuildPanelTest]::SendMessageTimeout($owned,0x111,[UIntPtr]105,[IntPtr]::Zero,2,1000,[ref]$reply) -eq [IntPtr]::Zero){throw 'Could not close the exact owned panel.'}
        if(!$p.WaitForExit(10000) -or $p.ExitCode -ne 0){throw 'Owned panel did not close normally.'}
        Write-Host "PASS: actual installed panel displays exact build $Expected; closed and paused."
    }finally{
        if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
        $p.Dispose()
    }
}
function Invoke-InstalledProbe([string]$Arch) {
    Remove-Item -LiteralPath 'ui-acceptance.txt' -ErrorAction SilentlyContinue
    $binary=Join-Path $base "$Arch\CybTypeTsfProbe.exe"
    $rc=Run-Process $binary @('--acceptance') 90000
    if(Test-Path 'ui-acceptance.txt'){
        Copy-Item 'ui-acceptance.txt' (Join-Path $logs "$Arch-ui-acceptance.txt")
        Get-Content 'ui-acceptance.txt'
    }
    if($rc -ne 0){throw "$Arch installed actual input test failed or was skipped: $rc"}
    if(!(Test-Path 'ui-acceptance.txt')){throw "Missing $Arch acceptance report."}
    Write-Host "PASS: actual input using installed $Arch profile/module."
}
# Disposable hosted runner only: establish a known two-stock-keyboard fixture.
# This is test setup, never a step executed by the installer or on a user PC.
function Initialize-StockFixture {
    if(!(Get-Command New-WinUserLanguageList -ErrorAction SilentlyContinue) -or
       !(Get-Command Set-WinUserLanguageList -ErrorAction SilentlyContinue)){
        throw 'International language-list fixture unavailable.'
    }
    $list=New-WinUserLanguageList -Language 'en-US'
    $list.Add('ru-RU')
    Set-WinUserLanguageList -LanguageList $list -Force
    Start-Sleep -Seconds 2
    $tips=@(Get-WinUserLanguageList | ForEach-Object {$_.InputMethodTips} | Where-Object {$_ -match '^[0-9A-Fa-f]{4}:[0-9A-Fa-f]{8}$'} | Sort-Object -Unique)
    if($tips.Count -ne 2 -or $tips -notcontains '0409:00000409' -or $tips -notcontains '0419:00000419'){
        throw 'Could not establish exactly the two ordinary US/Russian stock keyboard IDs.'
    }
    Write-Host 'PASS: disposable runner fixture has exact US and Russian standard keyboards.'
}
function Assert-StockFixture([string]$Stage,[int]$Owned) {
    $rows=@(& $check64 --profile-inventory)
    if($LASTEXITCODE -ne 0){throw "Profile inventory failed at $Stage"}
    $rows | ForEach-Object {Write-Host "$Stage TSF: $_"}
    foreach($lang in 'EN','RU'){
        $enumerated=if($Owned -eq 1){'[01]'}else{'0'}
        $pattern="^$lang stock=1 enumerated=$enumerated registered=$Owned enabled=$Owned$"
        if(@($rows | Where-Object {$_ -match $pattern}).Count -ne 1){
            throw "Unexpected stock/owned TSF profile set at $Stage for $lang"
        }
    }
    $tips=@(Get-WinUserLanguageList | ForEach-Object {$_.InputMethodTips} | Where-Object {$_ -match '^[0-9A-Fa-f]{4}:[0-9A-Fa-f]{8}$'} | Sort-Object -Unique)
    if($tips.Count -ne 2 -or $tips -notcontains '0409:00000409' -or $tips -notcontains '0419:00000419'){
        throw "Ordinary keyboard IDs changed at $Stage."
    }
    if($Owned -eq 1 -and @($rows | Where-Object {$_ -match 'enumerated=0 registered=1'}).Count){
        Write-Host 'LIMITATION: legacy profile registered and enabled but not yet enumerated in modern TSF; Win+Space UI count not verified.'
    }
    $rc=Run-Process $rawProbe @('--stock-layouts') 60000
    if(Test-Path 'stock-layout-acceptance.txt'){
        Copy-Item 'stock-layout-acceptance.txt' (Join-Path $logs "stock-$Stage.txt")
        Get-Content 'stock-layout-acceptance.txt'
    }
    if($rc -ne 0){throw "Stock input was not fully verified at $Stage (exit $rc)"}
    Write-Host "PASS: exact ordinary keyboard IDs, owned profile inventory and actual stock input at $Stage."
}
function Standard-Keyboard {
    & $check64 --standard-input
    if($LASTEXITCODE -ne 0){throw 'Could not positively select a standard US keyboard before removal.'}
}
# REG_MULTI_SZ pending rename operations can contain empty target strings.
# Read the exact raw value without changing or printing the system list.
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;
public static class CybTypePendingDeleteTest {
 [DllImport("advapi32.dll", CharSet=CharSet.Unicode)]
 private static extern int RegQueryValueEx(SafeRegistryHandle key, string name, IntPtr reserved, out uint type, byte[] data, ref uint size);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
 private static extern uint GetLongPathName(string shortName,StringBuilder longName,uint length);
 private static string Canonical(string value) {
  if(String.IsNullOrEmpty(value))return "";
  if(value.StartsWith(@"\??\",StringComparison.Ordinal)||value.StartsWith(@"\\?\",StringComparison.Ordinal))value=value.Substring(4);
  var buffer=new StringBuilder(32768);
  uint n=GetLongPathName(value,buffer,(uint)buffer.Capacity);
  return n>0&&n<buffer.Capacity?buffer.ToString():value;
 }
 public static bool Contains(string file) {
  using(var key=Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Session Manager",false)) {
   if(key==null)return false;
   foreach(string value in new[]{"PendingFileRenameOperations","PendingFileRenameOperations2"}){
    uint type=0,size=0;
    if(RegQueryValueEx(key.Handle,value,IntPtr.Zero,out type,null,ref size)!=0||type!=7||size<4||size>1048576||size%2!=0)continue;
    byte[] data=new byte[size];
    if(RegQueryValueEx(key.Handle,value,IntPtr.Zero,out type,data,ref size)!=0)continue;
    var entries=Encoding.Unicode.GetString(data,0,(int)size).Split('\0');
    // Match canonical long paths as Windows/Inno may queue an 8.3 path.
    for(int i=0;i+1<entries.Length;i+=2)
     if(!String.IsNullOrEmpty(entries[i])&&String.Equals(Canonical(entries[i]),Canonical(file),StringComparison.OrdinalIgnoreCase)&&String.IsNullOrEmpty(entries[i+1]))return true;
   }
   return false;
  }
 }
}
'@
function Is-ScheduledDelete([string]$File){
    return [CybTypePendingDeleteTest]::Contains($File)
}
function Remove-Preview {
    Standard-Keyboard
    $uninstaller=Join-Path $base 'unins000.exe'
    if(!(Test-Path -LiteralPath $uninstaller -PathType Leaf)){throw 'Exact uninstaller is absent.'}
    Require-Exit $uninstaller @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',('/LOG="' + (Join-Path $logs 'remove.log') + '"'))
    # Inno's first process launches a second uninstall phase. Wait until
    # its exact log is closed and successful before checking queued files.
    $rawLog=$null
    for($i=0;$i -lt 60;$i++){
        try{
            $candidate=[System.IO.File]::ReadAllText((Join-Path $logs 'remove.log'))
            if($candidate -match 'Uninstallation process succeeded\.' -and $candidate -match 'Log closed\.'){
                $rawLog=$candidate;break
            }
        }catch [System.IO.IOException]{}
        Start-Sleep -Milliseconds 250
    }
    if(!$rawLog){throw 'Uninstaller second phase did not report completed cleanup.'}
    $script:installed=$false
    foreach($view in 'Registry64','Registry32'){
        $b=Open-Machine $view
        try{
            $k=$b.OpenSubKey($key)
            if($k){$k.Dispose();throw "Registration remains in $view after uninstall."}
        }finally{$b.Dispose()}
    }
    foreach($file in 'x64\CybTypeTsf.dll','x86\CybTypeTsf.dll','x64\CybTypeControl.exe','unins000.exe'){
        $full=Join-Path $base $file
        if(Test-Path -LiteralPath $full){
            $literal=[regex]::Escape("Deleting file: $full")
            $ownLog=$rawLog -match ("(?im)"+$literal+"[^\r\n]*\r?\n[^\r\n]*Will delete on restart\.") -and $rawLog -match 'Need to restart Windows\? Yes'
            if($file.EndsWith('CybTypeTsf.dll') -and (Is-ScheduledDelete $full)){
                Write-Host "PASS: loaded owned DLL $file queued for deletion at restart (registry entry verified; restart itself not tested)."
            }elseif($file.EndsWith('CybTypeTsf.dll') -and $ownLog){
                Write-Host "PASS: installer explicitly queued exact owned DLL $file for deletion on restart (installer log verified; no reboot or independent registry match)."
            }else{throw "Installed file remains without verified pending deletion: $file"}
        }
    }
    & $check64 --absent
    if($LASTEXITCODE -ne 0){throw 'x64 COM or language registration remains after uninstall.'}
    & $check32 --absent
    if($LASTEXITCODE -ne 0){throw 'x86 COM or language registration remains after uninstall.'}
    Write-Host 'PASS: both registry views and language profiles removed; files removed or exact locked DLL queued for restart.'
}
try {
    Assert-Clean
    Initialize-StockFixture
    Assert-StockFixture 'before-install' 0
    $aclCode=Test-SecureDirectory $env:ProgramFiles
    if($aclCode -ne 0){throw "Default Program Files ACL did not pass the read-only owner/access check: $aclCode (see CYBTYPE_ACL reason above)."}
    Write-Host 'PASS: default Program Files directory owner and ACL verified.'
    $defaultSupported = $null -ne (Get-Command Get-WinDefaultInputMethodOverride -ErrorAction SilentlyContinue)
    if($defaultSupported){$before=(Get-WinDefaultInputMethodOverride | ConvertTo-Json -Compress -Depth 4)}
    # Refuse a pre-existing, deliberately created own-CLSID fixture.
    $fixture = Open-Machine 'Registry32'
    $fixtureKey=$fixture.CreateSubKey($key)
    try{
        $fixtureKey.SetValue('', 'CYBTYPE_SYNTHETIC_CONFLICT')
        $rc=Run-Process $SetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'conflict.log') + '"'))
        if($rc -eq 0 -or $fixtureKey.GetValue('') -ne 'CYBTYPE_SYNTHETIC_CONFLICT' -or (Test-Path -LiteralPath $base)){
            throw 'Installer did not preserve the synthetic pre-existing registration.'
        }
        Write-Host 'PASS: setup refused the conflicting existing registration without modifying it.'
    }finally{
        $same=$fixtureKey.GetValue('') -eq 'CYBTYPE_SYNTHETIC_CONFLICT'
        $fixtureKey.Dispose()
        if($same){$fixture.DeleteSubKeyTree($key,$false)}
        $fixture.Dispose()
    }
    Assert-Clean
    # Verify a new, deliberately weak ancestor is rejected. Never touch an
    # existing parent directory or ACL; this test is disposable hosted CI only.
    $parent=Split-Path $base
    if(Test-Path -LiteralPath $parent){throw 'Expected fresh synthetic ancestor path.'}
    New-Item -ItemType Directory -Path $parent | Out-Null
    $originalAcl=Get-Acl -LiteralPath $parent
    try {
        $acl=Get-Acl -LiteralPath $parent
        $sid=[System.Security.Principal.SecurityIdentifier]::new('S-1-5-11')
        $acl.SetOwner([System.Security.Principal.SecurityIdentifier]::new('S-1-5-32-544'))
        $rule=[System.Security.AccessControl.FileSystemAccessRule]::new($sid,'Modify','ContainerInherit,ObjectInherit','None','Allow')
        $acl.AddAccessRule($rule);Set-Acl -LiteralPath $parent -AclObject $acl
        if((Test-SecureDirectory $parent) -ne 12){throw 'Synthetic weak parent did not produce the expected untrusted-write denial.'}
        $rc=Run-Process $SetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'weak-parent.log') + '"'))
        if($rc -eq 0 -or (Test-Path -LiteralPath $base) -or (Read-Registration 'Registry64') -or (Read-Registration 'Registry32')){throw 'Weak ancestor was not refused.'}
        if(!(Select-String -Quiet -SimpleMatch 'ACL verifier exit code: 12' (Join-Path $logs 'weak-parent.log'))){throw 'Setup did not independently verify the synthetic untrusted-write denial.'}
        Write-Host 'PASS: setup refused the synthetic weak ancestor ACL.'
    } finally {
        Set-Acl -LiteralPath $parent -AclObject $originalAcl
        if(!(Get-ChildItem -LiteralPath $parent -Force)){Remove-Item -LiteralPath $parent}
    }
    Assert-Clean
    Require-Exit $SetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'install.log') + '"'))
    $installed=$true
    Test-Registered
    Assert-StockFixture 'installed' 1
    Assert-PanelBuildIdentity $BuildId
    foreach($d in @((Split-Path $base),$base,(Join-Path $base 'x64'),(Join-Path $base 'x86'))){
        $aclCode=Test-SecureDirectory $d
        if($aclCode -ne 0){throw "Installed directory ACL did not pass owner/access check: $aclCode (see CYBTYPE_ACL reason)."}
    }
    if($defaultSupported -and (Get-WinDefaultInputMethodOverride | ConvertTo-Json -Compress -Depth 4) -ne $before){
        throw 'Installer changed the Windows default input method override.'
    }
    Invoke-InstalledProbe 'x64'
    Invoke-InstalledProbe 'x86'
    Assert-StockFixture 'installed-after-native' 1

    # A user-authored synthetic dictionary must survive removal. No real file is overwritten.
    $personal=Join-Path $env:LOCALAPPDATA 'CybSpark\CybType\personal.txt'
    if(Test-Path -LiteralPath $personal){throw 'Unexpected existing settings file; not overwritten.'}
    New-Item -ItemType Directory -Path (Split-Path $personal) -Force | Out-Null
    [System.IO.File]::WriteAllText($personal,("# Synthetic preservation test only" + [Environment]::NewLine),[System.Text.UTF8Encoding]::new($false))
    $personalHash=(Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash
    # Hold both exact old DLLs open without delete sharing. This reproduces
    # the uninstall failure mode of an application retaining its TSF module.
    foreach($arch in 'x64','x86'){
        $locks += [System.IO.File]::Open((Join-Path $base "$arch\CybTypeTsf.dll"),[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    }
    Standard-Keyboard
    # Same-build package must refuse while installed without unregistering.
    $rc=Run-Process $SetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'same-build.log') + '"'))
    if($rc -eq 0){throw 'Same-build update was not refused.'}
    Test-Registered
    Write-Host 'PASS: same-build update refused with current registration intact.'
    # Foreign x86 registration must not be removed by update.
    $b=Open-Machine 'Registry32'
    $k=$b.OpenSubKey("$key\InprocServer32",$true)
    $prev=$k.GetValue('')
    try{
        $k.SetValue('','C:\CYBTYPE_SYNTHETIC_FOREIGN.dll')
        $rc=Run-Process $NextSetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'foreign-upgrade.log') + '"'))
        if($rc -eq 0 -or $k.GetValue('') -ne 'C:\CYBTYPE_SYNTHETIC_FOREIGN.dll' -or (Test-Path -LiteralPath $nextBase)){throw 'Foreign update fixture was not preserved.'}
    }finally{$k.SetValue('',$prev);$k.Dispose();$b.Dispose()}
    Test-Registered
    Write-Host 'PASS: foreign registration blocks update without changing current installation.'
    # Untrusted uninstaller ACL must fail closed even inside protected directory.
    $uninstaller=Join-Path $oldBase 'unins000.exe'
    $originalUninstallAcl=Get-Acl -LiteralPath $uninstaller
    try{
        $weak=Get-Acl -LiteralPath $uninstaller
        $sid=[System.Security.Principal.SecurityIdentifier]::new('S-1-5-11')
        $weak.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new($sid,'Modify','Allow'))
        Set-Acl -LiteralPath $uninstaller -AclObject $weak
        $rc=Run-Process $NextSetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'weak-upgrade.log') + '"'))
        if($rc -eq 0 -or (Test-Path -LiteralPath $nextBase)){throw 'Weak uninstaller ACL did not stop upgrade.'}
        if(!(Select-String -Quiet -SimpleMatch 'ACL verifier exit code: 12' (Join-Path $logs 'weak-upgrade.log'))){throw 'Updater did not reject synthetic untrusted-write uninstaller.'}
    }finally{Set-Acl -LiteralPath $uninstaller -AclObject $originalUninstallAcl}
    Test-Registered
    Write-Host 'PASS: writable old uninstaller refused without removing current version.'
    if(Test-Path -LiteralPath $nextBase){throw 'Unexpected next-build directory.'}
    $base=$nextBase
    # In the real user flow run only the new installer, never a separate
    # uninstaller. Both old modules remain locked throughout.
    Require-Exit $NextSetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'next-install.log') + '"')) 180000
    $installed=$true
    if(!(Select-String -Quiet -SimpleMatch 'Verified previous build removal completed.' (Join-Path $logs 'next-install.log'))){throw 'New installer did not verify prior removal.'}
    Test-Registered
    Assert-StockFixture 'updated' 1
    Assert-PanelBuildIdentity $NextBuildId
    foreach($arch in 'x64','x86'){
        $oldDll=Join-Path $oldBase "$arch\CybTypeTsf.dll"
        $newDll=Join-Path $base "$arch\CybTypeTsf.dll"
        if(!(Test-Path -LiteralPath $oldDll -PathType Leaf) -or !(Test-Path -LiteralPath $newDll -PathType Leaf) -or (Is-ScheduledDelete $newDll)){throw "New $arch path missing or queued for deletion."}
    }
    # Reusing the exact old build while its files remain must refuse without
    # replacing the new installation (preflight before removal).
    $rc=Run-Process $SetupPath @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + (Join-Path $logs 'locked-old-build.log') + '"'))
    if($rc -eq 0){throw 'Locked old build directory was reused.'}
    Test-Registered
    Write-Host 'PASS: new installer automatically replaced old version without restart; locked old build cannot replace it.'
    # Verify the same exact user fixture survived both uninstallation and the
    # next installation, then remove only our synthetic bytes so the isolated
    # input probe can run (it intentionally requires empty personal settings).
    if(!(Test-Path -LiteralPath $personal) -or (Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash -ne $personalHash){
        throw 'Upgrade did not preserve the synthetic personal dictionary.'
    }
    Write-Host 'PASS: existing personal dictionary survived replacement installation.'
    $personalBytes=[System.IO.File]::ReadAllBytes($personal)
    Remove-Item -LiteralPath $personal
    Invoke-InstalledProbe 'x64'
    Invoke-InstalledProbe 'x86'
    Assert-StockFixture 'updated-after-native' 1
    if(Test-Path -LiteralPath $personal){throw 'Input probe left unexpected personal settings.'}
    [System.IO.File]::WriteAllBytes($personal,$personalBytes)
    Write-Host 'PASS: different build registered and actual input tested in both bitnesses, without Windows restart, while old DLLs remain locked.'
    foreach($lock in $locks){$lock.Dispose()};$locks=@()
    Remove-Preview
    Assert-StockFixture 'uninstalled' 0
    if(!(Test-Path -LiteralPath $personal) -or (Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash -ne $personalHash){
        throw 'Uninstall did not preserve the synthetic personal dictionary.'
    }
    Write-Host 'PASS: uninstall preserved user settings.'
    if($defaultSupported -and (Get-WinDefaultInputMethodOverride | ConvertTo-Json -Compress -Depth 4) -ne $before){
        throw 'Install/uninstall changed the Windows default input method override.'
    }

    $rc=Run-Process $rawProbe @('--post-uninstall') 60000
    if(Test-Path 'post-uninstall.txt'){
        Copy-Item 'post-uninstall.txt' (Join-Path $logs 'post-uninstall.txt')
        Get-Content 'post-uninstall.txt'
    }
    if($rc -ne 0){throw "Ordinary typing after uninstall not verified: $rc"}
    Write-Host 'PASS: installer dual-architecture lifecycle and normal Windows typing after uninstall.'
} finally {
    foreach($lock in $locks){$lock.Dispose()}
    if($installed){
        try{
            # Never remove an unexpected registration manually.
            $a=Read-Registration 'Registry64';$b=Read-Registration 'Registry32'
            if($a -and $b -and $a.Path -eq (Join-Path $base 'x64\CybTypeTsf.dll') -and $b.Path -eq (Join-Path $base 'x86\CybTypeTsf.dll')){
                Remove-Preview
            }
        }catch{Write-Warning "Disposable runner cleanup did not complete: $_"}
    }
    if($personalHash -and (Test-Path -LiteralPath $personal) -and (Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash -eq $personalHash){
        Remove-Item -LiteralPath $personal
    }
    Stop-Transcript
}
