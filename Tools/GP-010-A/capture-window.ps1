param([int]$TargetPid,[string]$Out)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class GP010Capture {
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd,IntPtr hdc,uint flags);
 [StructLayout(LayoutKind.Sequential)] public struct RECT {public int Left,Top,Right,Bottom;}
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out RECT r);
}
'@
$p=Get-Process -Id $TargetPid
if($p.ProcessName -ne 'UnrealEditor' -or $p.MainWindowHandle -eq 0){throw 'Wrong target'}
$h=$p.MainWindowHandle
$r=New-Object GP010Capture+RECT
$null=[GP010Capture]::GetClientRect($h,[ref]$r)
$b=New-Object Drawing.Bitmap($r.Right,$r.Bottom)
$g=[Drawing.Graphics]::FromImage($b)
$dc=$g.GetHdc()
try{$ok=[GP010Capture]::PrintWindow($h,$dc,3)}finally{$g.ReleaseHdc($dc);$g.Dispose()}
try{if(!$ok){throw 'PrintWindow failed'};$b.Save($Out,[Drawing.Imaging.ImageFormat]::Png);$small=New-Object Drawing.Bitmap($b,640,360);$small.Save("$Out.jpg",[Drawing.Imaging.ImageFormat]::Jpeg);$small.Dispose()}finally{$b.Dispose()}
Get-Item "$Out.jpg" | Select-Object Length
Get-FileHash $Out
