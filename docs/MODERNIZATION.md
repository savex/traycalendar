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
  again with `-Part windows`, `-Part holidays` and `-Part look`, in a desktop session.

`TrayCalendar.sln` opens in Visual Studio 2022 and later, for x86 and x64. It builds
into `build_output\vs\` and uses the newest toolset installed. The released programs
come from the script, not from the project.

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
- **Tray icon:** left-click shows and hides the calendar, right-click opens a menu, and
  the icon returns after Explorer restarts.
- **Single copy:** starting the app again shows the copy already running.

### Holidays

Holidays have red numbers and a small dot under the day
(`screenshots/holidays.png`). Hovering over a holiday shows its name and text from `hdays.dat`
(`screenshots/tooltip.png`); other days show no tooltip. Hovering over
a month's name lists the holidays in that month. Each line under
`[HOLYDAYS]` is `day;month;name;text~`. The file can be UTF-8 or Windows-1251, and
is read at start and on restart (Ctrl+Alt+Shift+W). Easter, days counted from it, and
days such as the second Sunday of May are worked out for each year; the README has the
format. The date test checks them for 2024-2032.

The backslash include path in `SystemTrayIcon.cpp` was also changed so that
non-Microsoft compilers accept it.

### New look

- **Colours:** light or dark, following the Windows setting for apps, and changing with it
  while the program runs (`screenshots/dark.png`). High contrast uses the system colours.
- **Grid:** no lines or stripes; only the main month is shaded, and today is in a circle.
  Month names are in one row, with the year when it is not the current one.
- **Windows 11:** rounded corners and the Segoe UI font. Windows 10 has square corners.
- **Buttons:** fewer months, more months and close. Close hides the calendar; quitting is
  in the tray menu.
- **Tray icon:** shows the day of the month and changes at midnight, also while the
  calendar is hidden.
- **Language:** the registry value `Language` is `ru` or `uk`.
- **Other months:** the mouse wheel or arrow keys move through time; a click on the date or
  Home returns to today. The window keeps its width while moving.

### Code rework

Done before the new look, with no visible change.

- **Drawing:** everything is drawn in one place, off-screen, and only the part that
  changed is copied to the window. The 50 ms redraw timer is gone: the clock wakes the
  program once a second, and tooltips use their own timer.
- **Dates:** `CalculateMonth` steps through day numbers instead of month-length tables.
  It gives the same layout as the old code for every date in 2024-2032, for 3-7 months.
- **Duplicate code:** there is one cleanup, one way to quit and one tooltip. The source
  went from about 1,700 to 1,100 lines.

Pictures of the old and new versions match exactly at 100% and 150%. At 200% the edges
of the text differ by one brightness level out of 255.
