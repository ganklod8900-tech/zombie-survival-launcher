param([Parameter(Mandatory)][string]$Executable,[Parameter(Mandatory)][string]$OutputDirectory)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class ZSNativeCapture {
 [StructLayout(LayoutKind.Sequential)] public struct Rect {public int L,T,R,B;}
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c,string t);
 [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageTimeout(IntPtr h,uint msg,IntPtr limit,[Out] StringBuilder text,uint flags,uint timeout,out UIntPtr result);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
}
'@
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
$previousLocal = $env:LOCALAPPDATA
$previousDPI = $env:ZS_UI_TEST_DPI
$previousCompact = $env:ZS_UI_TEST_COMPACT
$env:ZS_UI_TEST_COMPACT = $null
$env:LOCALAPPDATA = Join-Path $env:RUNNER_TEMP ('ZSVisualProfile-' + [guid]::NewGuid())
$p = $null
function Wait-Window([System.Diagnostics.Process]$process) {
 for ($i=0;$i -lt 50;$i++) {
   Start-Sleep -Milliseconds 150
   $process.Refresh()
   if ($process.HasExited) {throw 'Launcher exited early'}
   if ($process.MainWindowHandle -ne 0) {return $process.MainWindowHandle}
 }
 throw 'Launcher window did not appear'
}
function Wait-NamedWindow([string]$title) {
 for ($i=0;$i -lt 40;$i++) {
   Start-Sleep -Milliseconds 150
   $window = [ZSNativeCapture]::FindWindow('ZSCoopLauncherWindow',$title)
   if ($window -ne [IntPtr]::Zero) {return $window}
 }
 throw "Window did not appear: $title"
}
function Read-Control([IntPtr]$window,[int]$id) {
 $handle = [ZSNativeCapture]::GetDlgItem($window,$id)
 $text = New-Object System.Text.StringBuilder 4096
 $result = [UIntPtr]::Zero
 $read = [ZSNativeCapture]::SendMessageTimeout($handle,0xD,[IntPtr]$text.Capacity,$text,2,2000,[ref]$result)
 if ($read -eq [IntPtr]::Zero) {throw "Control $id did not respond"}
 return $text.ToString()
}
function Invoke-Command([IntPtr]$window,[int]$id) {
 [ZSNativeCapture]::PostMessage($window,0x111,[IntPtr]$id,[IntPtr]::Zero) | Out-Null
 Start-Sleep -Milliseconds 350
}
function Close-CapturedWindow([IntPtr]$window) {
 [ZSNativeCapture]::PostMessage($window,0x10,[IntPtr]::Zero,[IntPtr]::Zero) | Out-Null
}
function Capture-Window([IntPtr]$window,[string]$name,[switch]$CheckPrimary) {
 $bounds = New-Object ZSNativeCapture+Rect
 [ZSNativeCapture]::GetWindowRect($window,[ref]$bounds) | Out-Null
 $image = New-Object System.Drawing.Bitmap ($bounds.R-$bounds.L),($bounds.B-$bounds.T)
 $surface = [System.Drawing.Graphics]::FromImage($image)
 try {
   $context = $surface.GetHdc()
   try {
     if (-not [ZSNativeCapture]::PrintWindow($window,$context,2)) {throw 'PrintWindow failed'}
   } finally {$surface.ReleaseHdc($context)}
   if ($CheckPrimary) {
     foreach ($id in @(105,110,142)) {
       $control = New-Object ZSNativeCapture+Rect
       [ZSNativeCapture]::GetWindowRect([ZSNativeCapture]::GetDlgItem($window,$id),[ref]$control) | Out-Null
       if ($control.L -lt $bounds.L -or $control.R -gt $bounds.R -or $control.T -lt $bounds.T -or $control.B -gt $bounds.B) {throw "Control $id is clipped"}
       if ($id -eq 105) {
         $face=$image.GetPixel($control.L-$bounds.L+10,$control.T-$bounds.T+10)
         if ($face.R -lt 220 -or ($face.R-$face.G) -lt 25 -or ($face.G-$face.B) -lt 60) {throw "Primary button is not amber: $face"}
       }
     }
     $colors = @{}
     for ($i=0;$i -lt 24;$i++) {
       $x = [int]($image.Width*(.70+.18*($i%6)/6))
       $y = [int]($image.Height*(.23+.28*[Math]::Floor($i/6)/4))
       $colors[$image.GetPixel($x,$y).ToArgb()] = $true
     }
     if ($colors.Count -lt 12) {throw 'The illustrated scene did not render'}
   }
   if ($name) {$image.Save((Join-Path $OutputDirectory $name),[System.Drawing.Imaging.ImageFormat]::Png)}
 } finally {$surface.Dispose();$image.Dispose()}
}

try {
 $env:ZS_UI_TEST_DPI = '96'
 $p=Start-Process $Executable -PassThru
 $window=Wait-Window $p
 if ((Read-Control $window 105) -ne 'Выбрать папку GTA') {throw 'Unexpected fresh-profile primary action'}
 Capture-Window $window 'launcher.png' -CheckPrimary
 Invoke-Command $window 131
 if ((Read-Control $window 105) -ne 'Подключиться') {throw 'Unexpected friend action'}
 if ([ZSNativeCapture]::IsWindowVisible([ZSNativeCapture]::GetDlgItem($window,172))) {throw 'Password appeared before it was needed'}
 Capture-Window $window 'launcher-friend.png' -CheckPrimary
 Invoke-Command $window 161
 if (-not [ZSNativeCapture]::IsWindowVisible([ZSNativeCapture]::GetDlgItem($window,172))) {throw 'Password could not be revealed'}
 Invoke-Command $window 105
 if ((Read-Control $window 173) -notmatch 'Проверь приглашение или адрес') {throw 'Missing inline address error'}
 Capture-Window $window 'launcher-error.png'
 Invoke-Command $window 130
 Invoke-Command $window 189
 if ((Read-Control $window 173) -notmatch '24,6 из 46,0') {throw 'Download progress missing'}
 Capture-Window $window 'launcher-download.png'
 Invoke-Command $window 132
 if ((Read-Control $window 173) -notmatch 'отменена') {throw 'Cancel did not end the operation'}
 Invoke-Command $window 110
 $settings=Wait-NamedWindow 'Настройки · Zombie Survival'
 Invoke-Command $settings 151
 Capture-Window $settings 'launcher-settings.png'
 Invoke-Command $settings 184
 Capture-Window $settings 'launcher-graphics-advanced.png'
 Close-CapturedWindow $settings
 Start-Sleep -Milliseconds 250
 Close-CapturedWindow $window
 if (-not $p.WaitForExit(15000)) {throw 'Launcher did not close'}
 $fixture=Start-Process $Executable -ArgumentList '--capture-save-fixture' -Wait -PassThru
 if ($fixture.ExitCode -ne 0) {throw 'SQLite capture fixture did not initialize'}
 foreach ($dpi in @('96','120','144','192')) {
   $env:ZS_UI_TEST_DPI=$dpi
   if ($dpi -eq "192") {$env:ZS_UI_TEST_COMPACT = "1"}
   $p=Start-Process $Executable -PassThru
   $window=Wait-Window $p
   Start-Sleep -Milliseconds 650
   if ((Read-Control $window 105) -ne 'Войти в мир') {throw "Saved-world action did not render at $dpi DPI"}
   $name = switch ($dpi) {'96' {'launcher-resume.png'} '192' {'launcher-compact.png'} default {''}}
   Capture-Window $window $name -CheckPrimary
   if ($dpi -eq '96') {
     Invoke-Command $window 139
     $settings=Wait-NamedWindow 'Настройки · Zombie Survival'
     Capture-Window $settings 'launcher-saves.png'
     Close-CapturedWindow $settings
     Invoke-Command $window 133
     $invite=Wait-NamedWindow 'Пригласить друга'
     Capture-Window $invite 'launcher-invite.png'
     Close-CapturedWindow $invite
   }
   Close-CapturedWindow $window
   if (-not $p.WaitForExit(15000)) {throw "Window did not close at $dpi DPI"}
 }
} finally {
 $env:LOCALAPPDATA=$previousLocal
 $env:ZS_UI_TEST_DPI=$previousDPI
 $env:ZS_UI_TEST_COMPACT=$previousCompact
 if ($null -ne $p -and -not $p.HasExited) {$p.Kill()}
}
