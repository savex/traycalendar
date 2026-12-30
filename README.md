# TrayCalendar

A small, fast calendar for the Windows system tray that shows several months at
once. Written in C++ on the bare Win32 API in 2006, and updated for Windows 11 in
2026.

![Seven months side by side, with today and the holidays marked](docs/screenshots/holidays.png)

- 3 to 7 months side by side, one week per column
- Holidays from a text file you can edit
- Today's date in the tray icon
- Light or dark, following Windows
- One small program: nothing to install, no other files needed except the holidays
- Sits above the taskbar and scales with the display

The calendar is in Russian or Ukrainian. The About window is in Russian.

![The dark calendar, in Ukrainian](docs/screenshots/dark.png)

## Install

Download `TrayCalendar-x64.exe` and `hdays.dat` from [`dist/`](dist/), keep them in
the same folder and run the program. On 32-bit Windows, use `TrayCalendar-x86.exe`.
The programs are not signed, so Windows may warn before the first run.

It was tested on Windows 11.

## Use

| Action | What it does |
|---|---|
| Click the tray icon, or Ctrl+Alt+Shift+Z | Show or hide the calendar |
| Right-click the tray icon | Menu: show or hide, about, quit |
| **+** and **−**, or Page Up / Page Down | One month more or fewer |
| Mouse wheel, or the left and right arrow keys | Earlier or later months |
| Click the date at the bottom, or Home | Back to today |
| Point at a holiday | Its name and description |
| Point at a month's name | The holidays in that month |
| **×** | Hide; the program keeps running in the tray |
| Ctrl+Alt+Shift+Q | Quit |
| Ctrl+Alt+Shift+W | Restart, to read changed settings and holidays |
| Alt+? | About, with the hotkeys in use |

### Language

Set the text value `Language` in `HKEY_CURRENT_USER\Software\TrayCalendar` to `ru`
for Russian or `uk` for Ukrainian, then restart the program with Ctrl+Alt+Shift+W.
Holidays appear as written in `hdays.dat`.

### Hotkeys

The three Ctrl+Alt+Shift hotkeys work everywhere in Windows. To change them, edit
these text values in `HKEY_CURRENT_USER\Software\TrayCalendar`, then restart the
program:

- `HotkeyShow`
- `HotkeyRestart`
- `HotkeyQuit`

Write them like `Ctrl+Alt+K` or `Win+F9`. An empty value turns the hotkey off.

### Holidays

`hdays.dat` has one holiday per line under `[HOLYDAYS]`: day, month, name and
description.

```
1;1;Новый год;Первый день года.~
```

For holidays that move from year to year, write one of these in place of the day:

| Line | When |
|---|---|
| `easter;0;Пасха;…~` | Orthodox Easter; the second number is days after it, so `49` is Trinity Sunday |
| `easter-west;0;Пасха;…~` | Western (Catholic and Protestant) Easter |
| `sun2;5;День матери;…~` | Second Sunday of May; use `mon` to `sun` with `1` to `5`, or `-1` for the last |

Save the file as UTF-8 or Windows-1251, then restart the program.

## Build

On Windows, with Visual Studio or its Build Tools (C++):

```
tools\build-windows.cmd
```

On an Apple Silicon Mac, `tools/build-mac.sh` cross-compiles with Apple clang, the
linker that comes with Rust, and mingw-w64. The programs go to `dist/`.

`TrayCalendar.sln` is there for working in Visual Studio 2022 or later.

## Test

- `tests/calendar_check.sh` (macOS) compares the calendar with real dates for
  2024–2032.
- `tests/windows/ui.ps1` runs the program on Windows and checks its behaviour. Build
  with `tools\build-windows.cmd test` first.

[docs/MODERNIZATION.md](docs/MODERNIZATION.md) has the details of the 2026 update.

## Licence

[MIT](LICENSE)
