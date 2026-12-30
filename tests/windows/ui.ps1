# UI test. First run: tools\build-windows.cmd test
# Then run this from a desktop session (not plain SSH), once with -Part basic and
# once with -Part windows. Each part takes under a minute.
# Results go to build_output\ui.log and build_output\*.png. It stops without
# changing anything if TrayCalendar settings already exist for this user.
param([ValidateSet('basic','windows')]$Part='basic')
$ErrorActionPreference='Continue'
$root=(Resolve-Path "$PSScriptRoot\..\..").Path; $d="$root\build_output"; $log="$d\ui-$Part.log"; Remove-Item "$d\ui.done","$log" -EA 0
function L($m){Add-Content $log $m}
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;using System.Text;using System.Runtime.InteropServices;
public struct R{public int l,t,r,b;}
public static class W{
 public delegate bool P(IntPtr h,IntPtr l);
 [DllImport("user32")]public static extern bool EnumWindows(P p,IntPtr l);
 [DllImport("user32")]public static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
 [DllImport("user32",CharSet=CharSet.Unicode)]public static extern int GetClassName(IntPtr h,StringBuilder s,int n);
 [DllImport("user32")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32")]public static extern bool GetWindowRect(IntPtr h,out R r);
 [DllImport("user32")]public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32")]public static extern int GetGuiResources(IntPtr p,int f);
 [DllImport("user32",CharSet=CharSet.Unicode)]public static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 public static string Title(IntPtr h){var s=new StringBuilder(99);GetWindowText(h,s,99);return s.ToString();}
 [DllImport("user32")]public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
 [DllImport("user32")]public static extern bool SystemParametersInfo(int a,int b,out R r,int c);
 [DllImport("user32")]public static extern bool RegisterHotKey(IntPtr h,int id,int m,int k);
 [DllImport("user32")]public static extern bool UnregisterHotKey(IntPtr h,int id);
 [DllImport("user32",CharSet=CharSet.Unicode)]public static extern int RegisterWindowMessage(string s);
 [DllImport("user32",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string t);
 [StructLayout(LayoutKind.Sequential)]struct ID{public int cb;public IntPtr h;public int id;public Guid g;}
 [StructLayout(LayoutKind.Explicit,Size=976)]struct ND{[FieldOffset(0)]public int cb;[FieldOffset(8)]public IntPtr h;[FieldOffset(16)]public int id;}
 [DllImport("shell32")]static extern int Shell_NotifyIconGetRect(ref ID i,out R r);
 [DllImport("shell32",CharSet=CharSet.Unicode)]static extern bool Shell_NotifyIconW(int m,ref ND d);
 public static bool HasIcon(IntPtr h){var i=new ID();i.cb=Marshal.SizeOf(typeof(ID));i.h=h;i.id=1;R r;return Shell_NotifyIconGetRect(ref i,out r)==0;}
 public static bool DropIcon(IntPtr h){var d=new ND();d.cb=976;d.h=h;d.id=1;return Shell_NotifyIconW(2,ref d);}
 public static bool Free(int m,int k){bool ok=RegisterHotKey(IntPtr.Zero,77,m,k);if(ok)UnregisterHotKey(IntPtr.Zero,77);return ok;}
 public static IntPtr Find(int pid){IntPtr f=IntPtr.Zero;EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);if(p==pid){var s=new StringBuilder(99);GetClassName(h,s,99);if(s.ToString()=="TRAYCALENDAR"){f=h;return false;}}return true;},IntPtr.Zero);return f;}
}
'@
[void][W]::SetThreadDpiAwarenessContext([IntPtr](-4))
$key='HKCU:\Software\TrayCalendar'
if(Test-Path $key){L 'ABORT settings key already exists'; New-Item "$d\ui.done" -Force|Out-Null; exit}
$procs=@()
function Post($p,$m,$w,$l=0){[void][W]::PostMessage([W]::Find($p.Id),$m,[IntPtr]$w,[IntPtr]$l)}
function Rect($p){$r=New-Object R;[void][W]::GetWindowRect([W]::Find($p.Id),[ref]$r);$r}
function Width($p){$r=Rect $p;$r.r-$r.l}
function Shot($p,$n){$r=Rect $p;$b=New-Object Drawing.Bitmap ($r.r-$r.l),($r.b-$r.t);$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen($r.l,$r.t,0,0,$b.Size);$b.Save("$d\$n.png");$g.Dispose();$b.Dispose()}
function Go($exe){$p=Start-Process "$root\$exe" -PassThru;$script:procs+=$p;[void]$p.Handle;Start-Sleep -m 900;Post $p 0x312 101;Start-Sleep -m 700;$p}
function Quit($p,$n){Post $p 0x312 102;if($p.WaitForExit(3000)){L "$n quit exit=$($p.ExitCode)"}else{L "$n DID NOT QUIT";$p.Kill()}}
function SetReg($v,$t){if(!(Test-Path $key)){New-Item $key|Out-Null};New-ItemProperty $key MonthNumberToDisplay -Value $v -PropertyType $t -Force|Out-Null}
try{
if($Part -eq 'basic'){
 # default, no key; page up/down; restarts
 $p=Go 'dist\TrayCalendar-x64.exe'; $w3=Width $p; L "default width=$w3 visible=$([W]::IsWindowVisible([W]::Find($p.Id)))"; Shot $p 'm3'
 $want=-join(0x41A,0x430,0x43B,0x435,0x43D,0x434,0x430,0x440,0x44C|%{[char]$_}); L "title correct=$([W]::Title([W]::Find($p.Id)) -ceq $want)"
 $ws=@();1..5|%{Post $p 0x101 0x21;Start-Sleep -m 300;$ws+=Width $p}; L "PgUp widths=$ws"; Start-Sleep -m 400; Shot $p 'm7'
 $ws=@();1..5|%{Post $p 0x101 0x22;Start-Sleep -m 300;$ws+=Width $p}; L "PgDn widths=$ws"
 $g=@([W]::GetGuiResources($p.Handle,0));1..6|%{Post $p 0x312 103;Start-Sleep -m 700;$g+=[W]::GetGuiResources($p.Handle,0)}; L "GDI per restart=$g"
 Post $p 0x312 101;Start-Sleep -m 300;L "after restart, one toggle hides: visible=$([W]::IsWindowVisible([W]::Find($p.Id)))"
 Quit $p 'x64'; L "saved=$((Get-ItemProperty $key).MonthNumberToDisplay)"
 # bad settings
 foreach($c in @(@(20,'DWord'),@(0,'DWord'),@('a long text value','String'),@(5,'DWord'))){SetReg $c[0] $c[1];$p=Go 'dist\TrayCalendar-x64.exe';L "reg $($c[1]) '$($c[0])' width=$(Width $p) alive=$(-not $p.HasExited)";Quit $p 'reg'}
 # other builds
 SetReg 3 DWord
 foreach($e in @('dist\TrayCalendar-x86.exe','dist\TrayCalendar-mac-x64.exe','dist\TrayCalendar-mac-x86.exe'|?{Test-Path "$root\$_"})){$p=Go $e;L "$e width=$(Width $p)";Shot $p ($e -replace '\W','_');Quit $p $e}
 # midnight + tooltip, fake clock starts 2027-12-31 23:59:50
 SetReg 5 DWord
 $p=Go 'build_output\FakeClock.exe'; Start-Sleep -m 1500; Shot $p 'before'; Start-Sleep 9; Shot $p 'after'
 $r=Rect $p; $l=(90 -shl 16) -bor 100; Post $p 0x200 0 $l; Start-Sleep -m 2000; Shot $p 'tip_on'; Post $p 0x2A3 0; Start-Sleep -m 700; Shot $p 'tip_off'
 $l=(10 -shl 16) -bor 100; Post $p 0x200 0 $l; Start-Sleep -m 2000; Shot $p 'tip_month'; Post $p 0x2A3 0
 Quit $p 'fake'
}else{
 function Vis($p){[W]::IsWindowVisible([W]::Find($p.Id))}
 function Place($p){$a=New-Object R;[void][W]::SystemParametersInfo(0x30,0,[ref]$a,0);$r=Rect $p;"gap to work area right=$($a.r-$r.r) bottom=$($a.b-$r.b)"}
 # hotkeys: 1=Alt 2=Ctrl 4=Shift; Z=0x5A W=0x57 Q=0x51 F9=0x78
 L "before start: new hotkeys free=$([W]::Free(7,0x5A)) $([W]::Free(7,0x57)) $([W]::Free(7,0x51))"
 $p=Go 'dist\TrayCalendar-x64.exe'; $h=[W]::Find($p.Id)
 L "running: old Ctrl+Shift+Z/W/Q free=$([W]::Free(6,0x5A)) $([W]::Free(6,0x57)) $([W]::Free(6,0x51)); new ones free=$([W]::Free(7,0x5A)) $([W]::Free(7,0x57)) $([W]::Free(7,0x51))"
 L "placement: $(Place $p)"
 $v=@(Vis $p);foreach($m in 0x201,0x201,0x204,0x204){Post $p 0x400 1 $m;Start-Sleep -m 300;$v+=Vis $p}; L "left,left,right,right click visible=$v"
 # Explorer restart: drop the icon, then send the message Explorer sends
 $i=@([W]::HasIcon($h));[void][W]::DropIcon($h);Start-Sleep -m 400;$i+=[W]::HasIcon($h);Post $p ([W]::RegisterWindowMessage('TaskbarCreated')) 0;Start-Sleep -m 600;$i+=[W]::HasIcon($h); L "tray icon at start, lost, restored=$i"
 # second copy
 Post $p 0x400 1 0x201;Start-Sleep -m 300;$a=Vis $p;$q=Start-Process "$root\dist\TrayCalendar-x64.exe" -PassThru;[void]$q.Handle;$e=$q.WaitForExit(3000);Start-Sleep -m 400
 L "second copy: exited=$e, first was visible=$a now=$(Vis $p)"; if(!$e){$q.Kill()}
 Post $p 0x111 104;Start-Sleep -m 700;$ab=[W]::FindWindow('#32770','About');$r=New-Object R;[void][W]::GetWindowRect($ab,[ref]$r)
 if($ab -ne [IntPtr]::Zero){$b=New-Object Drawing.Bitmap ($r.r-$r.l),($r.b-$r.t);$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen($r.l,$r.t,0,0,$b.Size);$b.Save("$d\about.png");[void][W]::PostMessage($ab,0x111,[IntPtr]1,[IntPtr]0);Start-Sleep -m 300}else{L 'ABOUT NOT FOUND'}
 Quit $p 'windows'; $k=Get-ItemProperty $key; L "saved hotkeys: $($k.HotkeyShow) | $($k.HotkeyRestart) | $($k.HotkeyQuit)"
 # changed, empty and wrong hotkey text
 New-ItemProperty $key HotkeyShow -Value 'ctrl + alt + F9' -Force|Out-Null;New-ItemProperty $key HotkeyQuit -Value '' -Force|Out-Null;New-ItemProperty $key HotkeyRestart -Value 'Shift+A' -Force|Out-Null
 $p=Go 'dist\TrayCalendar-x86.exe'; L "custom: Ctrl+Alt+F9 free=$([W]::Free(3,0x78)), emptied quit free=$([W]::Free(7,0x51)), wrong restart uses default, free=$([W]::Free(7,0x57))"; Quit $p 'custom'
 # scaling
 foreach($x in 120,144,192){$env:TC_DPI=$x;$p=Go 'build_output\FakeClock.exe';$r=Rect $p;L "dpi $x size=$($r.r-$r.l)x$($r.b-$r.t) $(Place $p)";Shot $p "dpi$x";Quit $p "dpi$x"}
 $env:TC_DPI=$null
}
}catch{L "ERROR $_"}finally{
 $procs|?{!$_.HasExited}|%{$_.Kill()}
 Remove-Item $key -Recurse -EA 0; L "key left=$(Test-Path $key)"
 New-Item "$d\ui.done" -Force|Out-Null
}
