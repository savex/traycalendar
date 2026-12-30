# UI test. First run: tools\build-windows.cmd test
# Then run this from a desktop session (not plain SSH), with -Part basic, then
# -Part windows, then -Part holidays. Each part takes under a minute.
# Results go to build_output\ui.log and build_output\*.png. It stops without
# changing anything if TrayCalendar settings already exist for this user.
param([ValidateSet('basic','windows','holidays')]$Part='basic')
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
}elseif($Part -eq 'windows'){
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
 # the corners and the Exit command
 function Strip($p,$x,$y,$w,$h){$r=Rect $p;$b=New-Object Drawing.Bitmap $w,$h;$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen(($r.l+$x),($r.t+$y),0,0,$b.Size);$g.Dispose();$m=New-Object IO.MemoryStream;$b.Save($m,[Drawing.Imaging.ImageFormat]::Bmp);$b.Dispose();[Convert]::ToBase64String($m.ToArray())}
 SetReg 3 DWord
 $p=Go 'build_output\FakeClock.exe';$r=Rect $p;$w=$r.r-$r.l;$h=$r.b-$r.t
 Post $p 0x201 0 ((($h-10) -shl 16) -bor ($w-10));Start-Sleep -m 300;L "bottom corner hides: visible=$(Vis $p) running=$(-not $p.HasExited)"
 Post $p 0x312 101;Start-Sleep -m 300;Post $p 0x201 0 ((10 -shl 16) -bor ($w-10));L "top corner quits=$($p.WaitForExit(3000)) exit=$($p.ExitCode)"
 $p=Go 'build_output\FakeClock.exe';Post $p 0x111 105;L "Exit command quits=$($p.WaitForExit(3000)) exit=$($p.ExitCode)"
 # the clock shows every second, and a tooltip goes away by itself after 4 seconds
 $env:TC_DATE='2027-05-03';$p=Go 'build_output\FakeClock.exe';$c=@{};$e=(Get-Date).AddMilliseconds(5000);while((Get-Date) -lt $e){$c[(Strip $p 22 ($h-20) ($w-44) 18)]=1;Start-Sleep -m 100};L "clock pictures in 5 s=$($c.Count)"
 $n=Strip $p 180 45 100 40;Post $p 0x200 0 ((10 -shl 16) -bor 172);$v=@();foreach($s in 600,900,2500,2000){Start-Sleep -m $s;$v+=($n -ne (Strip $p 180 45 100 40))};L "tooltip shown at 0.6, 1.5, 4, 6 s=$v";Quit $p 'expire';$env:TC_DATE=$null
 # scaling
 foreach($x in 120,144,192){$env:TC_DPI=$x;$p=Go 'build_output\FakeClock.exe';$r=Rect $p;L "dpi $x size=$($r.r-$r.l)x$($r.b-$r.t) $(Place $p)";Shot $p "dpi$x";Quit $p "dpi$x"}
 $env:TC_DPI=$null
}else{
 # Hover over "today" (found by its dark green) with the clock set to different days
 function Today($p){$r=Rect $p;$b=New-Object Drawing.Bitmap ($r.r-$r.l),($r.b-$r.t);$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen($r.l,$r.t,0,0,$b.Size);$g.Dispose()
  for($y=0;$y -lt $b.Height;$y+=4){for($x=0;$x -lt $b.Width;$x+=4){$c=$b.GetPixel($x,$y);if($c.R -eq 45 -and $c.G -eq 90 -and $c.B -eq 40){$b.Dispose();return @(($x+4),($y+4))}}};$b.Dispose()}
 # the tooltip frame is pure RGB(180,0,0) along the first column of the days area
 function Tip($p){$r=Rect $p;$b=New-Object Drawing.Bitmap 1,($r.b-$r.t);$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen(($r.l+21),$r.t,0,0,$b.Size);$g.Dispose();$n=0;for($y=0;$y -lt $b.Height;$y++){$c=$b.GetPixel(0,$y);if($c.R -eq 180 -and $c.G -eq 0 -and $c.B -eq 0){$n++}};$b.Dispose();$n}
 function Hover($date,$months,$name){SetReg $months DWord;$env:TC_DATE=$date;$p=Go 'build_output\FakeClock.exe';$t=Today $p;Post $p 0x200 0 (($t[1] -shl 16) -bor $t[0]);Start-Sleep -m 1700;L "$name $date months=$months tooltip height=$(Tip $p)";Shot $p "hol_$name";Quit $p $name}
 Hover '2027-01-01' 3 'newyear'; Hover '2027-03-08' 3 'long3'; Hover '2027-02-23' 7 'long7'; Hover '2027-05-01' 3 'weekend'; Hover '2027-03-09' 3 'ordinary'; Hover '2028-04-16' 3 'easter'; Hover '2027-06-20' 3 'trinity'; Hover '2028-05-14' 3 'mothers'
 # corner marks: count them at 100% scale, where a cell is 20 px and the step is 22
 function Marks($date,$months,$name){SetReg $months DWord;$env:TC_DATE=$date;$p=Go 'build_output\FakeClock.exe';Start-Sleep -m 300;$r=Rect $p;$b=New-Object Drawing.Bitmap ($r.r-$r.l),($r.b-$r.t);$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen($r.l,$r.t,0,0,$b.Size);$g.Dispose()
  $red=0;$light=0;for($x=39;$x -lt $b.Width-20;$x+=22){for($i=0;$i -lt 7;$i++){$c=$b.GetPixel($x,42+22*$i);if($c.R -eq 180 -and $c.G -eq 0){$red++};if($c.R -eq 245 -and $c.G -eq 255 -and $c.B -eq 245){$light++}}}
  L "$name $date months=$months marks red=$red today=$light";$b.Save("$d\hol_$name.png");$b.Dispose();Quit $p $name}
 Marks '2027-05-03' 3 'marks_may'; Marks '2027-01-01' 3 'marks_newyear'; Marks '2027-03-10' 7 'marks_seven'
 # hover over month names; count the pixels (one in four) that change below the header
 function Grab($p){$r=Rect $p;$b=New-Object Drawing.Bitmap ($r.r-$r.l),($r.b-$r.t);$g=[Drawing.Graphics]::FromImage($b);$g.CopyFromScreen($r.l,$r.t,0,0,$b.Size);$g.Dispose();$b}
 function CountChanged($a,$b){$n=0;for($y=42;$y -lt $a.Height-22;$y+=2){for($x=22;$x -lt $a.Width-22;$x+=2){if($a.GetPixel($x,$y).ToArgb() -ne $b.GetPixel($x,$y).ToArgb()){$n++}}};$n}
 SetReg 3 DWord;$env:TC_DATE='2027-05-03';$p=Go 'build_output\FakeClock.exe';$a=Grab $p
 foreach($h in @(@('may',172,10),@('june',270,30),@('april',75,30))){Post $p 0x200 0 (($h[2] -shl 16) -bor $h[1]);Start-Sleep -m 1700;$b=Grab $p;L "month $($h[0]) changed=$(CountChanged $a $b)";$b.Save("$d\hol_month_$($h[0]).png");$b.Dispose()}
 Post $p 0x2A3 0;Start-Sleep -m 500;$b=Grab $p;L "month after leaving changed=$(CountChanged $a $b)";Quit $p 'month'
 SetReg 7 DWord;$env:TC_DATE='2027-11-10';$p=Go 'build_output\FakeClock.exe';Post $p 0x200 0 ((10 -shl 16) -bor 560);Start-Sleep -m 1700;Shot $p 'hol_month_nextyear'
 Post $p 0x2A3 0;Start-Sleep -m 400;$a=Grab $p;Post $p 0x200 0 ((10 -shl 16) -bor 380);Start-Sleep -m 1700;$b=Grab $p;L "month november, no holidays, changed=$(CountChanged $a $b)";Quit $p 'nextyear'
 # UTF-8 file with two entries on one day, bad lines and an entry outside the section
 $f="$d\hdays.dat"; $save=[IO.File]::ReadAllBytes($f); $u=[char]0x416+[char]0x457
 try{[IO.File]::WriteAllText($f,"9;3;Outside;x~`r`n[HOLYDAYS]`r`n9;3;$u one;First~`r`n40;3;Bad;x~`r`nrubbish`r`n;;;`r`n9;3;Two & three`r`ntue2;3;Second Tuesday~`r`neaster-west;-19;Before Easter~`r`ntue6;3;Bad`r`nsun;3;Bad`r`neaster;999;Bad`r`n[EVENTS]`r`n9;3;Event;x~`r`n",(New-Object Text.UTF8Encoding $true));Hover '2027-03-09' 3 'utf8'
  Remove-Item $f;Hover '2027-01-01' 3 'nofile'}finally{[IO.File]::WriteAllBytes($f,$save)}
 $env:TC_DATE=$null
}
}catch{L "ERROR $_"}finally{
 $procs|?{!$_.HasExited}|%{$_.Kill()}
 Remove-Item $key -Recurse -EA 0; L "key left=$(Test-Path $key)"
 New-Item "$d\ui.done" -Force|Out-Null
}
