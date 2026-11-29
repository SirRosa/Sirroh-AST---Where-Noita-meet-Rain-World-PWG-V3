param([int]$TargetPid,[string]$Out)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class GP010Win {
 [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left,Top,Right,Bottom; }
 [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X,Y; }
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out RECT r);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref POINT p);
}
'@
$proc=Get-Process -Id $TargetPid
if($proc.ProcessName -ne 'UnrealEditor'){throw 'Not UE'}
$h=$proc.MainWindowHandle
if($h -eq 0){throw 'No main window'}
$prev=[GP010Win]::GetForegroundWindow()
[uint32]$owner=0
$null=[GP010Win]::GetWindowThreadProcessId($h,[ref]$owner)
if($owner -ne $TargetPid){throw 'Wrong window owner'}
try{
 $null=[GP010Win]::SetForegroundWindow($h)
 Start-Sleep -Milliseconds 750
 [uint32]$foreground=0
 $null=[GP010Win]::GetWindowThreadProcessId([GP010Win]::GetForegroundWindow(),[ref]$foreground)
 if($foreground -ne $TargetPid){throw 'Target window not foreground; no capture'}
 $r=New-Object GP010Win+RECT
 $pt=New-Object GP010Win+POINT
 $null=[GP010Win]::GetClientRect($h,[ref]$r)
 $null=[GP010Win]::ClientToScreen($h,[ref]$pt)
 $w=$r.Right-$r.Left;$height=$r.Bottom-$r.Top
 $bmp=New-Object Drawing.Bitmap($w,$height)
 $g=[Drawing.Graphics]::FromImage($bmp)
 try{$g.CopyFromScreen($pt.X,$pt.Y,0,0,$bmp.Size);$bmp.Save($Out,[Drawing.Imaging.ImageFormat]::Png)}finally{$g.Dispose();$bmp.Dispose()}
 [pscustomobject]@{pid=$TargetPid;hwnd=$h.ToInt64();foreground=$foreground;w=$w;h=$height;utc=[DateTime]::UtcNow.ToString('o');sha256=(Get-FileHash $Out).Hash.ToLowerInvariant()} | ConvertTo-Json | Set-Content "$Out.json"
 Get-Content "$Out.json"
}finally{if([GP010Win]::GetForegroundWindow() -eq $h -and $prev -ne $h){$null=[GP010Win]::SetForegroundWindow($prev)}}
