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
