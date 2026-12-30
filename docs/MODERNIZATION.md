# TrayCalendar on current Windows

Status as of 2026-12-30. Tested on Windows 11 Pro (build 26300, x64).

## Binaries

| File | Built with |
|---|---|
| `dist/TrayCalendar-x64.exe` | Visual Studio 2022 Build Tools; the one to use |
| `dist/TrayCalendar-x86.exe` | Same, 32-bit |
| `dist/TrayCalendar-mac-x64.exe`, `-mac-x86.exe` | Cross-compiled on macOS |

Keep `hdays.dat` in the same folder as the program; without it there are no
holiday tooltips. All are standalone and unsigned, so SmartScreen may warn about downloaded copies.

## Building and testing

- Windows: `tools\build-windows.cmd` (finds Visual Studio or Build Tools itself).
- macOS: `tools/build-mac.sh`. It uses the prebuilt `MyConfig/TrayCalendar.res`,
  so after changing `TrayCalendar.rc`, build on Windows and copy
  `build_output\x64\app.res` over it.
- Date test (macOS): `tests/calendar_check.sh` compares the calendar with real
  dates for 2024-2032.
- UI test (Windows): `tools\build-windows.cmd test`, then
  `powershell -ExecutionPolicy Bypass -File tests\windows\ui.ps1 -Part basic` and
  again with `-Part windows` and `-Part holidays`, in a desktop session.

The Visual Studio project still targets `v120` (VS 2013) and Win32 only. It builds
with these overrides:

    msbuild TrayCalendar.sln /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:WindowsTargetPlatformVersion=10.0.26100.0

## Fixed

1. **Settings read:** the registry buffer size was uninitialised. It is now set,
   and the result and type are checked.
2. **Memory overflow:** large month counts from the registry overflowed an array.
   Anything outside 3-7 now falls back to 3.
3. **Leap years:** February's length now follows the year it belongs to. Before,
   5- and 6-month views were wrong on 155 of 3288 days and the 7-month view on 305.
4. **Midnight:** the calendar rebuilds itself when the date changes.
5. **Page Up/Down:** the layout changes at once, with no restart.
6. **Smaller fixes:** tooltips clear when the mouse leaves, mouse tracking works at
   any window size, fonts are freed on restart, and show/hide state is right after
   a restart.

7. **Garbled text:** the app now uses the Unicode Windows API and
   `TrayCalendar.cpp` is UTF-8, so the title and tooltips read correctly whatever
   the system language (`screenshots/tooltip.png`). Tooltips use the calendar's font.

### Windows 10/11 changes

- **Hotkeys:** the defaults are now Ctrl+Alt+Shift+Z (show/hide), W (restart) and
  Q (quit), so Ctrl+Shift+Z/W/Q work in other programs again. To change them, edit
  `HotkeyShow`, `HotkeyRestart` and `HotkeyQuit` in
  `HKEY_CURRENT_USER\Software\TrayCalendar`, for example `Ctrl+Alt+K` or `Win+F9`,
  then restart the app. Empty text turns a hotkey off; invalid text means the
  default. The About box (Alt+?) shows the hotkeys in use and marks any that another
  program has taken.
- **Position:** the window sits in the bottom-right corner of the main screen's free
  area, clear of the taskbar, and follows taskbar and screen changes.
- **High DPI:** sizes and fonts scale with the main screen
  (`screenshots/scaled-200-percent.png`).
- **Tray icon:** left-click shows and hides the calendar, as right-click does, and
  the icon returns after Explorer restarts.
- **Single copy:** starting the app again shows the copy already running.

### Holidays

Holidays have red numbers and a small mark in the corner of the day
(`screenshots/holidays.png`). Hovering over a holiday shows its name and text from `hdays.dat`
(`screenshots/tooltip.png`); other days show no tooltip. Each line under
`[HOLYDAYS]` is `day;month;name;text~`. The file can be UTF-8 or Windows-1251, and
is read at start and on restart (Ctrl+Alt+Shift+W). Holidays that move from year to
year aren't supported.

The backslash include path in `SystemTrayIcon.cpp` was also changed so that
non-Microsoft compilers accept it.

## Still to do

### Optimisation and cleanup
- Replace the 50 ms redraw timer with repaints on change, drawn off-screen first.
  A one-second clock timer is enough.
- Replace the arithmetic in `CalculateMonth` with real date functions.
- Merge the duplicated cleanup, show/hide and tooltip code.
- The tooltip over the month names still shows placeholder text ("Подсказка!").
- Update the project: current toolset, x64, no `UpgradeFromVC71.props`.
- Stop tracking the Visual Studio caches (`TrayCalendar.sdf`, `ipch/`, about 64 MB)
  and the upgrade logs. `MyConfig/TrayCalendar.res` is needed by the macOS build.
- `README.md` is empty.
