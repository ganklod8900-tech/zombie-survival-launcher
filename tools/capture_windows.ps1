param([string]$Executable,[string]$Output,[string]$FriendOutput,[string]$SettingsOutput,[string]$ErrorOutput)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class ZSNativeCapture {
 [StructLayout(LayoutKind.Sequential)] public struct Rect {public int L,T,R,B;}
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
 [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageTimeout(IntPtr h,uint msg,IntPtr limit,[Out] System.Text.StringBuilder text,uint flags,uint timeout,out UIntPtr result);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
}
'@
$previous = $env:LOCALAPPDATA
$env:LOCALAPPDATA = Join-Path $env:RUNNER_TEMP 'ZSVisualProfile'
New-Item -ItemType Directory -Force $env:LOCALAPPDATA | Out-Null
$p = Start-Process $Executable -PassThru
try {
 for ($i=0;$i -lt 50;$i++) {Start-Sleep -Milliseconds 200;$p.Refresh();if ($p.MainWindowHandle -ne 0) {break}}
 if ($p.MainWindowHandle -eq 0) {throw 'Launcher window did not appear'}
 Start-Sleep -Milliseconds 500
 $rect=New-Object ZSNativeCapture+Rect
 [ZSNativeCapture]::GetWindowRect($p.MainWindowHandle,[ref]$rect) | Out-Null
 $bitmap=New-Object System.Drawing.Bitmap ($rect.R-$rect.L),($rect.B-$rect.T)
 $graphics=[System.Drawing.Graphics]::FromImage($bitmap)
 $dc=$graphics.GetHdc()
 try {if (-not [ZSNativeCapture]::PrintWindow($p.MainWindowHandle,$dc,2)) {throw 'PrintWindow failed'}} finally {$graphics.ReleaseHdc($dc)}
 $button=New-Object ZSNativeCapture+Rect
 $playHandle=[ZSNativeCapture]::GetDlgItem($p.MainWindowHandle,105)
 [ZSNativeCapture]::GetWindowRect($playHandle,[ref]$button) | Out-Null
 $caption=New-Object System.Text.StringBuilder 128
 $chars=[UIntPtr]::Zero
 $read=[ZSNativeCapture]::SendMessageTimeout($playHandle,0xD,[IntPtr]$caption.Capacity,$caption,2,2000,[ref]$chars)
 if ($read -eq [IntPtr]::Zero) {throw 'Primary action did not respond to WM_GETTEXT'}
 if ($caption.ToString() -ne 'Играть') {throw "Unexpected primary action on a fresh profile: $caption"}
 $face=$bitmap.GetPixel($button.L-$rect.L+10,$button.T-$rect.T+10)
 if ($face.R -lt 220 -or ($face.R-$face.G) -lt 25 -or ($face.G-$face.B) -lt 60) {throw "The main button was not painted amber: $face"}
 $footer=New-Object ZSNativeCapture+Rect
 [ZSNativeCapture]::GetWindowRect([ZSNativeCapture]::GetDlgItem($p.MainWindowHandle,135),[ref]$footer) | Out-Null
 if ($footer.B -gt $rect.B) {throw 'Footer is outside the window'}
 $bitmap.Save($Output,[System.Drawing.Imaging.ImageFormat]::Png)
 $graphics.Dispose();$bitmap.Dispose()
 function Save-Window([IntPtr]$window,[string]$path) {
   $bounds = New-Object ZSNativeCapture+Rect
   [ZSNativeCapture]::GetWindowRect($window,[ref]$bounds) | Out-Null
   $image = New-Object System.Drawing.Bitmap ($bounds.R-$bounds.L),($bounds.B-$bounds.T)
   $surface = [System.Drawing.Graphics]::FromImage($image)
   try {
     $context = $surface.GetHdc()
     try {
       if (-not [ZSNativeCapture]::PrintWindow($window,$context,2)) { throw 'PrintWindow failed' }
     } finally { $surface.ReleaseHdc($context) }
     $image.Save($path,[System.Drawing.Imaging.ImageFormat]::Png)
   } finally { $surface.Dispose();$image.Dispose() }
 }
 if ($FriendOutput) {
   [ZSNativeCapture]::PostMessage($p.MainWindowHandle,0x111,[IntPtr]131,[IntPtr]::Zero) | Out-Null
   Start-Sleep -Milliseconds 450
   $caption.Clear() | Out-Null
   [ZSNativeCapture]::SendMessageTimeout($playHandle,0xD,[IntPtr]$caption.Capacity,$caption,2,2000,[ref]$chars) | Out-Null
   if ($caption.ToString() -ne 'Подключиться') { throw "Friend action did not change: $caption" }
   $label = [ZSNativeCapture]::GetDlgItem($p.MainWindowHandle,140)
   $caption.Clear() | Out-Null
   [ZSNativeCapture]::SendMessageTimeout($label,0xD,[IntPtr]$caption.Capacity,$caption,2,2000,[ref]$chars) | Out-Null
   if ($caption.ToString() -ne 'Пароль сервера, если нужен') { throw "Missing optional password label: $caption" }
   Save-Window $p.MainWindowHandle $FriendOutput
 }
 if ($ErrorOutput) {
   [ZSNativeCapture]::PostMessage($p.MainWindowHandle,0x111,[IntPtr]105,[IntPtr]::Zero) | Out-Null
   $dialog = [IntPtr]::Zero
   for ($i = 0; $i -lt 30; $i++) {
     Start-Sleep -Milliseconds 150
     $dialog = [ZSNativeCapture]::FindWindow('#32770','Zombie Survival')
     if ($dialog -ne [IntPtr]::Zero) { break }
   }
   if ($dialog -eq [IntPtr]::Zero) { throw 'Empty server address did not show a validation error' }
   Save-Window $dialog $ErrorOutput
   [ZSNativeCapture]::PostMessage($dialog,0x10,[IntPtr]::Zero,[IntPtr]::Zero) | Out-Null
   Start-Sleep -Milliseconds 300
 }
 if ($SettingsOutput) {
   [ZSNativeCapture]::PostMessage($p.MainWindowHandle,0x111,[IntPtr]110,[IntPtr]::Zero) | Out-Null
   $settings = [IntPtr]::Zero
   for ($i = 0; $i -lt 30; $i++) {
     Start-Sleep -Milliseconds 150
     $settings = [ZSNativeCapture]::FindWindow('ZSCoopLauncherWindow','Настройки · Zombie Survival')
     if ($settings -ne [IntPtr]::Zero) { break }
   }
   if ($settings -eq [IntPtr]::Zero) { throw 'Settings did not appear' }
   [ZSNativeCapture]::PostMessage($settings,0x111,[IntPtr]151,[IntPtr]::Zero) | Out-Null
   Start-Sleep -Milliseconds 350
   Save-Window $settings $SettingsOutput
   [ZSNativeCapture]::PostMessage($settings,0x10,[IntPtr]::Zero,[IntPtr]::Zero) | Out-Null
 }
 [ZSNativeCapture]::PostMessage($p.MainWindowHandle,0x10,[IntPtr]::Zero,[IntPtr]::Zero) | Out-Null
 if (-not $p.WaitForExit(15000)) {throw 'Launcher did not close'}
} finally {$env:LOCALAPPDATA=$previous;if (-not $p.HasExited) {$p.Kill()}}
