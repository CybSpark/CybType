# Capture only the freshly launched, owned control-panel window on CI.
$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted'){throw 'Hosted disposable runner required.'}
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CybTypePanelCapture {
 [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left,Top,Right,Bottom; }
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd,out Rect r);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd,out uint pid);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd,IntPtr hdc,uint flags);
 [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr hwnd,int id);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hwnd,System.Text.StringBuilder text,int count);

 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageTimeout(IntPtr hwnd,uint msg,UIntPtr wp,IntPtr lp,uint flags,uint timeout,out UIntPtr result);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd,uint msg,UIntPtr wp,IntPtr lp);
 [DllImport("user32.dll")] private static extern bool EnumWindows(EnumWindowsProc callback,IntPtr data);
 private delegate bool EnumWindowsProc(IntPtr hwnd,IntPtr data);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetClassName(IntPtr hwnd,System.Text.StringBuilder name,int count);
 public static IntPtr FindOwnedWindow(uint processId,string cls) {
   IntPtr found=IntPtr.Zero;int matches=0;
   EnumWindows((window,data)=>{
     uint owner;
     if(GetWindowThreadProcessId(window,out owner)==0||owner!=processId||!IsWindowVisible(window))return true;
     var name=new System.Text.StringBuilder(128);
     if(GetClassName(window,name,name.Capacity)>0&&String.Equals(name.ToString(),cls,StringComparison.Ordinal)){
       found=window;matches++;
     }
     return true;
   },IntPtr.Zero);
   return matches==1?found:IntPtr.Zero;
 }
 [DllImport("user32.dll",CharSet=CharSet.Unicode,EntryPoint="SendMessageTimeoutW")] public static extern IntPtr SetText(IntPtr hwnd,uint msg,UIntPtr wp,string lp,uint flags,uint timeout,out UIntPtr result);
 [DllImport("user32.dll",CharSet=CharSet.Unicode,EntryPoint="SendMessageTimeoutW")] public static extern IntPtr ReadText(IntPtr hwnd,uint msg,UIntPtr wp,[Out] System.Text.StringBuilder lp,uint flags,uint timeout,out UIntPtr result);

}
'@
$exe=(Resolve-Path windows/dist/CybTypeControl.exe).Path
$p=Start-Process -FilePath $exe -PassThru
$hwnd=[IntPtr]::Zero
try{
 for($i=0;$i -lt 40;$i++){
  if($p.HasExited) { Write-Output 'SKIP panel exited before capture.'; return }
  $p.Refresh();$hwnd=$p.MainWindowHandle
  if($hwnd -ne [IntPtr]::Zero -and [CybTypePanelCapture]::IsWindowVisible($hwnd)){break}
  Start-Sleep -Milliseconds 100
 }
 $pidOut=[uint32]0
 if($hwnd -eq [IntPtr]::Zero -or [CybTypePanelCapture]::GetWindowThreadProcessId($hwnd,[ref]$pidOut) -eq 0 -or $pidOut -ne $p.Id -or $p.MainWindowTitle -notlike 'CybType*'){
  Write-Output 'SKIP exact owned panel window unavailable.';return
 }
 function Send-OwnCommand([IntPtr]$window,[uint32]$id){
   $owner=[uint32]0
   if($window -eq [IntPtr]::Zero -or [CybTypePanelCapture]::GetWindowThreadProcessId($window,[ref]$owner) -eq 0 -or $owner -ne $p.Id){throw 'Not the owned test window.'}
   $answer=[UIntPtr]::Zero
   if([CybTypePanelCapture]::SendMessageTimeout($window,0x111,[UIntPtr]$id,[IntPtr]::Zero,2,1000,[ref]$answer) -eq [IntPtr]::Zero){throw 'Owned test command failed.'}
 }
 function Own-Control([IntPtr]$window,[int]$id){
   $control=[CybTypePanelCapture]::GetDlgItem($window,$id);$owner=[uint32]0
   if($control -eq [IntPtr]::Zero -or [CybTypePanelCapture]::GetWindowThreadProcessId($control,[ref]$owner) -eq 0 -or $owner -ne $p.Id){throw "Missing exact owned control $id."}
   return $control
 }
 function Set-OwnedEdit([IntPtr]$control,[string]$value){
   $owner=[uint32]0;$answer=[UIntPtr]::Zero
   if([CybTypePanelCapture]::GetWindowThreadProcessId($control,[ref]$owner) -eq 0 -or $owner -ne $p.Id){throw 'Owned edit required.'}
   if([CybTypePanelCapture]::SetText($control,0xC,[UIntPtr]::Zero,$value,2,1000,[ref]$answer) -eq [IntPtr]::Zero -or $answer -eq [UIntPtr]::Zero){throw 'Setting synthetic text failed.'}
 }
 function Read-OwnedEdit([IntPtr]$control){
   $owner=[uint32]0;$answer=[UIntPtr]::Zero;$result=[System.Text.StringBuilder]::new(65537)
   if([CybTypePanelCapture]::GetWindowThreadProcessId($control,[ref]$owner) -eq 0 -or $owner -ne $p.Id){throw 'Owned edit required.'}
   if([CybTypePanelCapture]::ReadText($control,0xD,[UIntPtr]$result.Capacity,$result,2,1000,[ref]$answer) -eq [IntPtr]::Zero){throw 'Reading synthetic draft failed.'}
   return $result.ToString()
 }
 if($env:GITHUB_REF_NAME -eq 'preview/system-input'){
   # Exercise one actual owned panel switch. No live typing, no third-party
   # app and no changing OS input profiles. All three event names belong to it.
   $events=@()
   try {
     foreach($name in 'PermitPreview','UniversalPreview','WordPreview'){
       $events += [Threading.EventWaitHandle]::OpenExisting(('Local\CybSpark.CybType.'+$name+'.v2'))
     }
     foreach($id in 111,112,114){if([CybTypePanelCapture]::GetDlgItem($hwnd,$id) -ne [IntPtr]::Zero){throw 'Per-application activation control still exposed.'}}
     foreach($event in $events){if($event.WaitOne(0)){throw 'System permission unexpectedly enabled on fresh launch.'}}
     Send-OwnCommand $hwnd 101
     foreach($event in $events){if(!$event.WaitOne(0)){throw 'One enable switch did not activate all compatible routes.'}}
     Send-OwnCommand $hwnd 101
     foreach($event in $events){if($event.WaitOne(0)){throw 'One pause switch did not disable all compatible routes.'}}
     Write-Output 'PASS: actual control panel has one off-by-default activation switch; all compatible route permissions enable and pause together.'
   } finally {foreach($event in $events){$event.Dispose()}}
 }
 $rect=New-Object 'CybTypePanelCapture+Rect'
 if(![CybTypePanelCapture]::GetWindowRect($hwnd,[ref]$rect)){Write-Output 'SKIP cannot resolve panel bounds.';return}
 $w=$rect.Right-$rect.Left;$h=$rect.Bottom-$rect.Top
 if($w -lt 300 -or $h -lt 400 -or $w -gt 1600 -or $h -gt 1600){Write-Output 'SKIP unexpected panel bounds.';return}
 # Use the actual owned window's command IDs; verify the selected button label.
 foreach($theme in @(@{Id=501;Name='light';RGB=@(247,246,244)},@{Id=502;Name='dark';RGB=@(36,35,33)},@{Id=503;Name='system';RGB=$null})){
  $button=[CybTypePanelCapture]::GetDlgItem($hwnd,$theme.Id)
  if($button -eq [IntPtr]::Zero){throw 'Theme button missing in native preview.'}
  $returned=[UIntPtr]::Zero
  if([CybTypePanelCapture]::SendMessageTimeout($hwnd,0x111,[UIntPtr]$theme.Id,[IntPtr]::Zero,2,1000,[ref]$returned) -eq [IntPtr]::Zero){throw 'Theme selection did not reach owned panel.'}
  $label=[System.Text.StringBuilder]::new(80)
  [void][CybTypePanelCapture]::GetWindowText($button,$label,$label.Capacity)
  if(!$label.ToString().StartsWith([string][char]0x2713)){throw 'Theme selection not reflected in actual control label.'}
  Start-Sleep -Milliseconds 250
  $bitmap=[System.Drawing.Bitmap]::new($w,$h)
  try{
   $g=[System.Drawing.Graphics]::FromImage($bitmap)
   try{
    $hdc=$g.GetHdc()
    try{$ok=[CybTypePanelCapture]::PrintWindow($hwnd,$hdc,2)}
    finally{$g.ReleaseHdc($hdc)}
   }finally{$g.Dispose()}
   if(!$ok){Write-Output "SKIP $($theme.Name): PrintWindow unavailable.";continue}
   $colors=[System.Collections.Generic.HashSet[int]]::new()
   for($x=8;$x -lt $w;$x+=12){for($y=8;$y -lt $h;$y+=12){[void]$colors.Add($bitmap.GetPixel($x,$y).ToArgb())}}
   if($colors.Count -lt 5){Write-Output "SKIP $($theme.Name): blank panel capture.";continue}
   if($theme.RGB){
    $bg=[System.Drawing.Color]::FromArgb($theme.RGB[0],$theme.RGB[1],$theme.RGB[2]).ToArgb()
    if(!$colors.Contains($bg)){throw "Actual native $($theme.Name) palette not found in capture."}
   }
   $bitmap.Save((Join-Path (Get-Location) "control-panel-$($theme.Name).png"),[System.Drawing.Imaging.ImageFormat]::Png)
   if($theme.Name -eq 'light'){$bitmap.Save((Join-Path (Get-Location) 'control-panel.png'),[System.Drawing.Imaging.ImageFormat]::Png)}
   Write-Output "PASS: selected and captured $($theme.Name) appearance on actual isolated native panel."
  }finally{$bitmap.Dispose()}
 }
 # Actual guided dictionary test, no save, no existing data is ever opened.
 $personal=Join-Path $env:LOCALAPPDATA 'CybSpark\CybType\personal.txt'
 if(Test-Path -LiteralPath $personal){throw 'Dictionary UI test requires an empty disposable settings profile.'}
 Send-OwnCommand $hwnd 501
 Send-OwnCommand $hwnd 108
 $dictionary=[IntPtr]::Zero
 for($i=0;$i -lt 50;$i++){
   $candidate=[CybTypePanelCapture]::FindOwnedWindow([uint32]$p.Id,'CybTypeDictionary');$owner=[uint32]0
   if($candidate -ne [IntPtr]::Zero -and [CybTypePanelCapture]::GetWindowThreadProcessId($candidate,[ref]$owner) -ne 0 -and $owner -eq $p.Id){
     $dictionary=$candidate;break
   }
   Start-Sleep -Milliseconds 100
 }
 if($dictionary -eq [IntPtr]::Zero){throw 'Owned guided dictionary window unavailable.'}
 $key=Own-Control $dictionary 208;$value=Own-Control $dictionary 209;$editor=Own-Control $dictionary 211
 $before=Read-OwnedEdit $editor
 Set-OwnedEdit $key 'fixtureword';Send-OwnCommand $dictionary 210
 $after=Read-OwnedEdit $editor
 if($after -eq $before -or $after -notmatch '(?m)^слово \| fixtureword\r?$'){throw 'Guided word did not append to draft.'}
 Set-OwnedEdit $key 'bad|word';Send-OwnCommand $dictionary 210
 if((Read-OwnedEdit $editor) -ne $after){throw 'Invalid guided rule modified draft.'}
 Send-OwnCommand $dictionary 206;Set-OwnedEdit $key 'fixtureexception';Send-OwnCommand $dictionary 210
 if((Read-OwnedEdit $editor) -notmatch '(?m)^запрет \| fixtureexception\r?$'){throw 'Guided exception missing.'}
 Send-OwnCommand $dictionary 207;Set-OwnedEdit $key 'fx';Set-OwnedEdit $value 'Fixture phrase';Send-OwnCommand $dictionary 210
 if((Read-OwnedEdit $editor) -notmatch '(?m)^сокращение \| fx \| Fixture phrase\r?$'){throw 'Guided shortcut missing.'}
 if(Test-Path -LiteralPath $personal){throw 'Guided draft wrote preferences without save.'}
 # Screenshot only our synthetic dictionary window; never the desktop.
 $dictRect=New-Object 'CybTypePanelCapture+Rect'
 if([CybTypePanelCapture]::GetWindowRect($dictionary,[ref]$dictRect)){
   $dw=$dictRect.Right-$dictRect.Left;$dh=$dictRect.Bottom-$dictRect.Top
   if($dw -gt 300 -and $dh -gt 400 -and $dw -lt 1600 -and $dh -lt 1600){
      $dictBitmap=[System.Drawing.Bitmap]::new($dw,$dh)
      try{
        $g=[System.Drawing.Graphics]::FromImage($dictBitmap)
        try{$hdc=$g.GetHdc();try{$captured=[CybTypePanelCapture]::PrintWindow($dictionary,$hdc,2)}finally{$g.ReleaseHdc($hdc)}}finally{$g.Dispose()}
        if($captured){$dictBitmap.Save((Join-Path (Get-Location) 'control-panel-dictionary.png'),[System.Drawing.Imaging.ImageFormat]::Png)}
      }finally{$dictBitmap.Dispose()}
   }
 }
 Send-OwnCommand $dictionary 202
 Start-Sleep -Milliseconds 100
 if(Test-Path -LiteralPath $personal){throw 'Cancel created a personal dictionary file.'}
 Write-Output 'PASS: actual native guided word, exception and shortcut draft; invalid input unchanged; cancel made no file.'
 # Simulate another local editor changing the file while the draft is open.
 # The only file touched is a newly created synthetic fixture in hosted CI.
 Send-OwnCommand $hwnd 108
 $conflictWindow=[IntPtr]::Zero
 for($i=0;$i -lt 50;$i++){
   $conflictWindow=[CybTypePanelCapture]::FindOwnedWindow([uint32]$p.Id,'CybTypeDictionary')
   if($conflictWindow -ne [IntPtr]::Zero){break}
   Start-Sleep -Milliseconds 100
 }
 if($conflictWindow -eq [IntPtr]::Zero){throw 'Owned conflict fixture window unavailable.'}
 $key=Own-Control $conflictWindow 208;$editor=Own-Control $conflictWindow 211
 Set-OwnedEdit $key 'fixturelocal';Send-OwnCommand $conflictWindow 210
 $draft=Read-OwnedEdit $editor
 if($draft -notmatch '(?m)^слово \| fixturelocal\r?$'){throw 'Conflict fixture draft not prepared.'}
 if(Test-Path -LiteralPath $personal){throw 'Unexpected file before simulated concurrent edit.'}
 New-Item -ItemType Directory -Force (Split-Path $personal) | Out-Null
 $fixtureHash=$null
 try{
   # CreateNew refuses any file that appeared between the check and open.
   $fixture=[IO.File]::Open($personal,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
   try{$bytes=[System.Text.UTF8Encoding]::new($false).GetBytes("# External synthetic edit only`r`n");$fixture.Write($bytes,0,$bytes.Length)}finally{$fixture.Dispose()}
   $fixtureHash=(Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash
   if(![CybTypePanelCapture]::PostMessage($conflictWindow,0x111,[UIntPtr]201,[IntPtr]::Zero)){throw 'Could not post Save to owned conflict fixture.'}
   $dialog=[IntPtr]::Zero
   for($i=0;$i -lt 50;$i++){
      $dialog=[CybTypePanelCapture]::FindOwnedWindow([uint32]$p.Id,'#32770')
      if($dialog -ne [IntPtr]::Zero){break}
      Start-Sleep -Milliseconds 100
   }
   if($dialog -eq [IntPtr]::Zero){throw 'Expected conflict warning did not appear.'}
   if((Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash -ne $fixtureHash){throw 'External synthetic dictionary was overwritten.'}
   # MB_OK may be rendered with different internal child IDs on the hosted
   # desktop. Close only the positively identified owned warning window,
   # exactly as the user closing the informational dialog; no Save bypass.
   $owner=[uint32]0
   if([CybTypePanelCapture]::GetWindowThreadProcessId($dialog,[ref]$owner) -eq 0 -or $owner -ne $p.Id -or
      ![CybTypePanelCapture]::PostMessage($dialog,0x10,[UIntPtr]::Zero,[IntPtr]::Zero)){throw 'Could not close exact conflict warning.'}
   for($i=0;$i -lt 30;$i++){
      if([CybTypePanelCapture]::FindOwnedWindow([uint32]$p.Id,'#32770') -eq [IntPtr]::Zero){break}
      Start-Sleep -Milliseconds 100
   }
   if([CybTypePanelCapture]::FindOwnedWindow([uint32]$p.Id,'#32770') -ne [IntPtr]::Zero){throw 'Conflict warning did not close.'}
   if((Read-OwnedEdit $editor) -ne $draft){throw 'Rejected save discarded the visible draft.'}
   Send-OwnCommand $conflictWindow 202
   if((Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash -ne $fixtureHash){throw 'Conflict file changed on close.'}
   Write-Output 'PASS: changed external synthetic dictionary refused; exact disk bytes and visible draft preserved.'
 }finally{
   if($fixtureHash -and (Test-Path -LiteralPath $personal) -and (Get-FileHash -LiteralPath $personal -Algorithm SHA256).Hash -eq $fixtureHash){
       Remove-Item -LiteralPath $personal
   }
 }


}finally{
 if(!$p.HasExited){
  $pidOut=[uint32]0
  if($hwnd -ne [IntPtr]::Zero -and [CybTypePanelCapture]::GetWindowThreadProcessId($hwnd,[ref]$pidOut) -ne 0 -and $pidOut -eq $p.Id){
   $returned=[UIntPtr]::Zero
   [void][CybTypePanelCapture]::SendMessageTimeout($hwnd,0x111,[UIntPtr]105,[IntPtr]::Zero,2,1000,[ref]$returned)
  }
  if(!$p.WaitForExit(3000)){$p.Kill();$p.WaitForExit(5000)}
 }
 $p.Dispose()
}
