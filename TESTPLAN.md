# PCDServerStatus Test Plan

This plan verifies that every function of PCDServerStatus works as specified.
It combines automated unit tests (run with `make test`) with manual test cases
for the parts that need a window, a display or a network.

## 1. Scope and approach

| Level | What it covers | How |
|-------|----------------|-----|
| **Automated** | Address validation, GMT / MET / countdown text, launch-time parsing, command-line parsing, window placement geometry | `make test` (Windows build, run under Windows or Wine) and `make test-linux` (native Linux, adds the settings-file, UTF-8, time and start-up checks); must report `0 failed` |
| **Manual functional** | Every control, menu item, shortcut, the ping monitor, the settings file, the window | The test cases in sections 4 to 13 |
| **Manual non-functional** | High-DPI, multiple monitors, robustness, resource use | Sections 14 and 15 |

**Pass criteria:** every test case marked *Must* passes; no crash, hang or visual
overlap is seen; `make test` reports `0 failed`. Record the result of each case in
the *Result* column (Pass / Fail / N/A) and note the build and tester in section 16.

### Test environment

- Windows 10 or 11, 64-bit. Run the cases on a 100% scaling display; repeat section 14 at 150% and 200%.
- A network where `127.0.0.1` answers and where a second address (for example `10.255.255.1`) does **not** answer. A working DNS server for the host-name cases.
- The executable built with `make` (and, for section 1, the unit tests built with `make test`).
- Start each section from a clean state unless told otherwise: delete `PCDServerStatus.ini`, or start with `--defaults`.
- To compare the clock with a reference, use a trusted UTC clock (for example `time.gov`, or `Get-Date -AsUTC` in PowerShell). Local time zone must **not** affect the GMT display; run the GMT cases with the PC set to a non-UTC zone.

### Default values (used as expected results)

Font Arial, size 100 px, auto-fit off, seconds on, 12-hour, text white, colons 80% white (`#CCCCCC`),
background black; MET shown, MET size 100%, GMT adjustment 0, launch 2026-01-01 00:00:00 GMT;
ping off, address `8.8.8.8`, interval 30 s, online color `#006400`, offline color `#8B0000`;
settings window shown, save-on-exit off.

## 2. Build and automated tests

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| B-1 | Clean build | `make clean`, then `make` | Builds with no errors or warnings; `PCDServerStatus.exe` is produced | |
| B-2 | Debug build | `make debug` | Builds with `-Wall -Wextra` and no warnings | |
| B-3 | Unit tests | `make test` | Prints `N checks, 0 failed` and exits with status 0 | |
| B-4 | Documentation | `make docs` | Finishes with no Doxygen warnings; README is the main page | |
| B-6 | Linux build | On Linux: `make linux` | `build-linux/pcdserverstatus` is built with no warnings | |
| B-7 | Linux unit tests | `make test-linux` | Prints `N checks, 0 failed` | |
| B-8 | Debian package | `make deb`, then `sudo apt install ./build-linux/pcdserverstatus_*.deb` | Installs; a menu entry with the clock icon appears; `pcdserverstatus` starts from the menu | |
| B-5 | Icon | Look at the exe in Explorer, the title bar and the taskbar | The cartoon clock icon is shown in all three | |

### Automated test coverage

| Area | Checked by `make test` |
|------|------------------------|
| IPv4 parsing and host-name rules | valid, invalid, boundary and edge strings; classification; text conversion |
| Launch time | parse and format; impossible dates (for example 2025-02-30) rejected; leap years |
| GMT text | 12- and 24-hour, midnight, noon, seconds hidden |
| MET text | after and before launch, seconds hidden (countdown rounds up), more than 999 days, invalid launch |
| Countdown text | seconds, minutes and hours forms |
| Command line | every option, on/off forms, ranges, errors, settings-file options, window sizes |

## 3. Start-up and defaults

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| S-1 | First start, no INI | Delete the INI; start the program | Window opens with the settings window shown, black background, GMT and MET in white; every control shows the default values above | |
| S-2 | Window title and menus | Look at the window | Title `PCDServerStatus`; menus **File**, **View**, **Help** | |
| S-3 | Single clean exit | Close the window with the X, then File ▸ Exit in a new run | Program ends in both cases; no INI is written (save-on-exit is off) | |
| S-4 | Minimum size | Drag the window smaller than the settings window | The window stops at a minimum size; no control is cut off | |

## 4. GMT clock

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| G-1 | Shows GMT, not local time | Set the PC to a non-UTC time zone; compare with a UTC reference | The GMT line matches UTC to within one second; the caption reads `GMT` | |
| G-2 | Updates every second | Watch the display for 10 seconds | The seconds advance by one each second with no skips and no flicker | |
| G-3 | 12-hour format | Select **12-hour** | Time shows with AM or PM; hours 1 to 12; 12:xx PM at noon, 12:xx AM after midnight (check with GMT adjustment if needed) | |
| G-4 | 24-hour format | Select **24-hour** | Hours 00 to 23; no AM/PM | |
| G-5 | Show seconds off | Untick **Show seconds** | GMT shows `H:MM` only; the display is not clipped | |
| G-6 | Show seconds on | Tick **Show seconds** | Seconds return, in both GMT and MET | |
| G-8 | Local time | Tick **Show local time instead of GMT** (or press **G**) | Caption reads `LOCAL`; the time matches the PC's clock, including the time zone and daylight saving; the MET does not change; 12/24-hour and seconds options still apply | |
| G-9 | Local time and adjustment | Set a GMT adjustment, then switch to local time | The local time is the plain system time (not adjusted); switching back shows the adjusted GMT | |
| G-7 | Colons and prefix color | Look at the colons and at `T+` | Colons and the `T+` / `T-` prefix are drawn in the colon color, the rest in the text color | |

## 5. Appearance controls

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| A-1 | Font list | Open the **Font** drop-down | Installed fonts are listed in alphabetical order; the current font is selected | |
| A-2 | Change font | Pick another font (for example Consolas) | GMT and MET change to that font at once | |
| A-3 | GMT size | Type 150 in **GMT size**; use the spin arrows | Text changes size immediately; the spin arrows change it by 1 | |
| A-4 | Size limits | Type 7, 2001, then 8 and 2000 | Values outside 8 to 2000 are ignored; 8 and 2000 are accepted | |
| A-5 | Text color | Click **Text color**, pick a color, press OK; repeat and press Cancel | Text takes the new color; Cancel changes nothing; the swatch on the button matches | |
| A-6 | Colon color | Click **Colon color**, pick a color | Colons and `T+` change color; text color is unchanged | |
| A-7 | Background color | Click **Background**, pick a color | Window background changes (with ping off); the control panel's own background does not | |
| A-8 | Panel not repainted | Change colors while ping is enabled | The group boxes and controls keep their static background | |
| A-9 | Text-box focus | Click in each edit box (size, interval, address, MET size, GMT adj) | Values stay visible while editing; no blank boxes | |

## 6. Auto-fit

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| F-1 | Enable auto-fit | Tick **Auto-fit to window** | Text grows to fill the window; the GMT size box is greyed out and shows the size in use | |
| F-2 | Resize larger | Drag the window wider and taller | Text grows with the window; nothing is clipped | |
| F-3 | Resize smaller | Drag the window smaller | Text shrinks to fit; never overlaps the status line | |
| F-4 | Proportion kept | Set MET size to 50%, then resize several times | MET stays at half the GMT size at every window size | |
| F-5 | Seconds toggle | Toggle seconds while auto-fit is on | Text re-fits (larger without seconds) | |
| F-6 | Show MET off | Untick **Show MET** with auto-fit on | GMT grows to use the space; no gap where the MET was | |
| F-7 | Disable auto-fit | Untick auto-fit | Size stops following the window; the GMT size box is editable again and keeps the last fitted size | |
| F-8 | Settings window hidden | Press **O** with auto-fit on | Text re-fits to the larger area | |

## 7. Mission Elapsed Time

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| M-1 | After launch | Set launch to 2026-01-01 00:00:00 | MET shows `T+DDD:HH:MM:SS` matching the days, hours, minutes, seconds since launch (check against a calculator) | |
| M-2 | Before launch | Set launch to a time 1 hour in the future | Shows `T-000:00:59:5x` counting **down** toward zero | |
| M-3 | Crossing launch | Set launch to 20 seconds in the future; watch through zero | Counts down `T-…:00:01`, then switches to `T+000:00:00:00` and counts up; no skipped or repeated second | |
| M-4 | Seconds hidden, after launch | Untick **Show seconds** | MET shows `T+DDD:HH:MM`; GMT also loses seconds | |
| M-5 | Seconds hidden, countdown | Launch 90 seconds ahead; seconds off | Shows `T-000:00:02` (rounds **up** to the minute); changes to `T-000:00:01` as the next minute starts | |
| M-6 | Large values | Set launch to 2020-01-01 | Days shown with three digits; for more than 999 days shows `T+1000:…` without clipping | |
| M-7 | Show MET off / on | Untick, then tick **Show MET** | MET block and the launch and size controls hide or disable and return; GMT is not disturbed | |
| M-8 | Launch picker | Click each part of **Launch (GMT)**; use the up/down arrows and type digits | Year, month, day, hour, minute and second change; the format reads `yyyy-MM-dd  HH:mm:ss GMT`; MET updates at once | |
| M-9 | MET size, spin and type | Set **MET size** to 50, 100, 200, 300; try 9 and 301 | MET text is that percentage of GMT; MET caption scales with it; 9 and 301 are rejected | |
| M-10 | GMT adjustment | Enter +37 in **GMT adj (s)**, then -37, then 0; try 1000 and -1000 | GMT **and** MET move by exactly that many seconds; 0 restores real time; values beyond ±999 are rejected | |
| M-11 | Negative entry | Type `-` and digits in **GMT adj (s)** | The minus sign is accepted; the spin arrows go below zero | |
| M-12 | Invalid launch time in INI | Put `LaunchTime=garbage` in the INI and load | The bad value is ignored and the launch time keeps its previous value; no crash | |
| M-13 | Leap day | Set launch 2028-02-29 00:00:00 | Accepted; 2027-02-29 is not selectable or is rejected when typed in the INI or command line | |

## 8. Ping monitor

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| P-1 | Ping disabled | Start with ping off | Status `Status: ping disabled`, countdown `Ping disabled`; background is the normal color; no network traffic | |
| P-2 | Online IPv4 | Address `127.0.0.1`, tick **Enable ping** | Within a few seconds: `Status: ON-LINE (<1 ms)` (or a ms value); background turns the online color | |
| P-3 | Offline IPv4 | Address `10.255.255.1` | After about 3 s: `OFF-LINE`; background turns the offline color | |
| P-4 | Host name | Address `localhost`, then a real host name | Resolves and shows ON-LINE with a time in ms | |
| P-5 | Unknown host | Address `no-such-host.invalid` | `OFF-LINE (host not found)`; offline color | |
| P-6 | Invalid text | Address `bad host!` or `999.1.1.1` | `INVALID HOST`; no ping is attempted; no crash | |
| P-7 | Address edit takes effect | Change the address while ping is running | Status goes to `checking...`, then reflects the **new** address; a late reply from the old address never overwrites it | |
| P-8 | Countdown | Interval 10, watch the countdown | `Next ping in 0:10` counts down once a second to 0:00, shows `Pinging...` during the ping, then restarts at the full interval | |
| P-9 | Interval limits | Set 1, 86400; try 0 and 86401 | 1 and 86400 accepted (86400 shows `Next ping in 24:00:00`); 0 and 86401 rejected | |
| P-10 | Ping now | Click **Ping now** (and press **P**) | A ping runs immediately; the countdown restarts after it finishes | |
| P-11 | Ping now while disabled | Untick **Enable ping**, click **Ping now** | Button is disabled; nothing happens | |
| P-12 | Disable during a ping | Untick **Enable ping** while `Pinging...` | Returns to the normal background and `Ping disabled`; a late result is ignored | |
| P-13 | Online color | Click **Online bg**, pick a color, force an ON-LINE result | Background uses the new color | |
| P-14 | Offline color | Click **Offline bg**, pick a color, force an OFF-LINE result | Background uses the new color | |
| P-15 | Responsiveness | Ping an address that does not answer; resize and type during the 3 s timeout | The window stays responsive (the ping runs on a separate thread) | |
| P-16 | Network change | Disconnect the network cable or Wi-Fi while pinging an online host, then reconnect | Switches to OFF-LINE, then back to ON-LINE at the next ping; no crash | |

## 9. Settings file

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| I-1 | Save | Change several settings; click **Save settings** | Message shows the path of `PCDServerStatus.ini` (next to the exe); the file has `[Clock]`, `[Ping]` and `[Application]` sections | |
| I-2 | Keys written | Open the INI | `[Clock]`: FontName, FontSize, ShowMET, METScalePercent, GMTAdjustSeconds, LaunchTime, AutoFit, ShowSeconds, Use24Hour, TextColor, SeparatorColor. `[Ping]`: Enabled, Address, IntervalSeconds, OnlineColor, OfflineColor. `[Application]`: window position, size, DPI, Maximized, BackgroundColor, ShowControls, SaveOnExit, CenterIfOffScreen, StartFullScreen | |
| I-3 | Round trip | Save; restart the program | Every setting, including colors, MET values and window position and size, is restored | |
| I-4 | Load | Save; change settings; click **Load settings** | Controls and display return to the saved values | |
| I-5 | Load, no file | Delete the INI; click **Load settings** | A "Settings file not found" message; current settings unchanged | |
| I-6 | Save on exit | Tick File ▸ **Save Settings on Exit**; change a setting; close the window | INI contains the new value; the menu item is ticked in the next run | |
| I-7 | Save on exit off | Untick it; change a setting; close | INI is unchanged | |
| I-8 | Out-of-range values | Edit the INI: `FontSize=99999`, `METScalePercent=5`, `IntervalSeconds=0`, `GMTAdjustSeconds=5000` | Values load clamped to the nearest limit; no crash | |
| I-9 | Missing keys | Delete some keys from the INI | Missing settings use their defaults | |
| I-10 | Old file | Use an INI without `SeparatorColor` or `GMTAdjustSeconds` | Loads; colon color defaults to `#CCCCCC`, adjustment to 0 | |
| I-11 | Read-only location | Put the exe where the INI cannot be written; click **Save settings** | A "Could not write settings" message; no crash | |

## 10. Window, settings window and menus

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| W-1 | Show / hide settings window | Press **O** or View ▸ **Settings...** | The control panel hides and the clock fills the window; pressing again restores it; the menu check follows | |
| W-2 | Placement restored | Move and resize the window; save; restart | The window reopens at the same place and size | |
| W-3 | Maximized restored | Maximize; save; restart | Reopens maximized | |
| W-4 | Off-screen position | Put `WindowX=-5000` in the INI; start | The window opens centered on a visible monitor | |
| W-17 | Enter full screen | Press **F11** (or View ▸ **Full Screen**) | The title bar, borders, menu and settings window disappear; the window covers the whole monitor it was on, including the task bar area; the clock is centered in the whole screen | |
| W-18 | Leave full screen | Press **F11** again | The previous window returns at the same position and size, with menu and settings window as before (shown or hidden); View ▸ **Full Screen** is ticked only while in full-screen mode | |
| W-25 | Esc leaves full screen | In full-screen mode press **Esc**; then press **Esc** in the normal window | The first returns to the normal window exactly as F11 does; the second does nothing; holding Esc acts once | |
| W-19 | Maximized before | Maximize, then F11, then F11 | The window returns maximized | |
| W-20 | Multi-monitor | Move the window to the second monitor (different size or scaling if possible); F11 | It covers that monitor only, with no gap or overlap; F11 returns it to the same monitor | |
| W-21 | Other functions in full screen | In full-screen mode use **M**, **G**, **:**, **+**, **-**, the wheel and **P**; press **O** | They work as normal; **O** does nothing (the settings window stays hidden); the ping background color still changes the whole screen | |
| W-22 | Save in full screen | In full-screen mode press **S**; leave full screen; look at the INI | `WindowX/Y/Width/Height` hold the normal window, not the monitor size; `StartFullScreen` is unchanged | |
| W-23 | Start in full screen (setting) | Tick **Start in full screen**, save, restart | The program opens full-screen; F11 returns to the normal window at the saved position | |
| W-24 | Start in full screen (INI) | Set `StartFullScreen=1` in the INI; start. Also set an off-screen `WindowX` and `CenterIfOffScreen=1` | Opens full-screen; the check box in the settings window (after leaving full screen) is ticked | |
| W-10 | Off-screen, multi-monitor | With two or more monitors, save `WindowX`/`WindowY` so the window lies beyond the right edge of the right-hand monitor (or below the bottom of the lower one); start | The window opens centered in the work area of the monitor nearest to the saved position, not on the primary monitor | |
| W-11 | Monitor unplugged | Save the window on a second monitor; disconnect that monitor; start | The window opens centered on the remaining monitor | |
| W-12 | Partly visible window | Save a position where the title bar is still visible on a monitor (for example only 150 px of the window shows); start | The window is left where it was saved | |
| W-13 | Only the bottom visible | Save a position where the title bar is above the top of the screen and only the bottom part of the window is on a monitor; start | The window is centered (its title bar could not be grabbed) | |
| W-14 | Check disabled | Set `CenterIfOffScreen=0` (or File ▸ **Center Window if Off-screen at Start-up** unticked, then save) and repeat W-10 | The window opens at the saved position, even if that is off-screen; the menu item is unticked | |
| W-15 | Option default and menu | Start with no INI file; open **File** | **Center Window if Off-screen at Start-up** is ticked; toggling it and saving writes `CenterIfOffScreen=0` / `1`; the check follows **Load settings** | |
| W-16 | Window larger than the monitor | Save a size larger than the nearest monitor's work area with an off-screen position; start | The window is reduced to fit and centered, fully visible | |
| W-5 | File menu | Open **File** | Save Settings (S), Load Settings (L), Save Settings on Exit, Center Window if Off-screen at Start-up, Exit; Save and Load work as in I-1 and I-4 | |
| W-8 | View menu | Open **View** with the settings window shown, then hidden | Items: Settings..., Show MET, Show Seconds, 24-Hour Time, Local Time instead of GMT, Auto-fit to Window, Full Screen (F11); each shows a check mark matching its current state, and choosing one changes it at once, with the settings window hidden or shown | |
| W-9 | Menu follows other changes | Change options with the keys, the controls or **Load settings**; reopen **View** | Check marks always match the current state | |
| W-6 | Help menu | Open **Help** | **Keyboard Shortcuts** (F1) opens the help screen; **User's Guide** and **About PCDServerStatus** are also listed | |
| W-6a | User's Guide | Copy `PCDServerStatus.exe` alone into an empty folder and choose **Help ▸ User's Guide** | The guide opens in the web browser as a formatted page (tables, headings and the screenshot; the page is extracted from the exe to `%TEMP%\PCDServerStatus\users-guide.html`, and is identical to `doc/users-guide.html`) | |
| W-6b | User's Guide while its page is open in the browser | Choose **Help ▸ User's Guide** twice | The guide opens again each time; no error message | |
| W-6c | About box | **Help ▸ About PCDServerStatus** | Shows the clock icon, name, version, author (Keith G. Chuvala) and MIT License, with a blue underlined **Project Home on GitHub** link (hand cursor; a click opens the project page in the browser; reachable with Tab+Space). Closes with OK / Enter / Esc | |
| W-7 | Tab order | Press Tab repeatedly | Focus moves through the controls in a sensible order; spin arrows respond to the Up and Down keys | |

## 11. Keyboard shortcuts

Run with the focus on the clock area (click on it first).

| ID | Key | Expected | Result |
|----|-----|----------|--------|
| K-1 | **O** / **o** | Show or hide the settings window | |
| K-2 | **+** (and **=**) | MET size up by 5 points, stops at 300% | |
| K-3 | **-** | MET size down by 5 points, stops at 10% | |
| K-4 | **S** / **s** | Settings saved (same message as the button) | |
| K-5 | **L** / **l** | Settings loaded | |
| K-6 | **P** / **p** | Ping now when ping is enabled; does nothing when it is disabled or a ping is already running | |
| K-13 | **G** / **g** | Main clock switches between GMT and local time; caption changes between `GMT` and `LOCAL`; the MET is unchanged; the check box follows | |
| K-12 | **M** / **m** | MET block hidden or shown; the **Show MET** check box follows; GMT re-fits when auto-fit is on | |
| K-7 | **:** / **;** | Seconds hidden or shown on both GMT and MET; the check box follows | |
| K-14 | **F11** | Full-screen mode switches on and off (see W-17 to W-25); works from a text box too; holding the key down acts once | |
| K-8 | **H**, **h**, **?**, **F1** | Help screen opens; **F1** also works with the focus in a text box | |
| K-9 | Typing in a text box | Type `s`, `o`, `+`, `-`, `p`, `h` in the address, size and interval boxes and in the font and launch controls | The characters are typed; **no** shortcut fires | |
| K-10 | Auto-repeat | Hold **O**, **S**, **L**, **P** and **H** down | Each acts once, not repeatedly | |
| K-11 | Focus on a button | Click **Ping now**, then press **O** | The shortcut still works | |

## 12. Mouse wheel

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| H-1 | Wheel up / down | Scroll over the clock area | MET size changes by 5 points per notch; limited to 10 to 300% | |
| H-2 | Ctrl + wheel | Hold **Ctrl** while scrolling | Changes by 1 point per notch | |
| H-3 | Over the panel | Scroll with the pointer over the settings window | MET size changes; the controls do not get stray changes (except a drop-down that is open) | |
| H-4 | Font list open | Open the font drop-down and scroll | The list scrolls; MET size does **not** change | |
| H-5 | Smooth wheel | Use a high-resolution wheel or touchpad | Small movements accumulate into whole steps; no jumpiness | |

## 13. Help screen

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| E-1 | Opens | Press **F1** or **H** | A window titled "Keyboard and Mouse Shortcuts" opens centered over the application | |
| E-2 | Contents | Read the window | Rows for O, +, -, S, L, P, : ;, Mouse wheel and the help keys; the note and the **OK** button are clearly separate from the rows (no overlap) | |
| E-3 | Closes | Press **Esc**, **Enter**, **F1**, **H**, **?**; or click **OK** or the X | The window closes in each case and the application is usable again | |
| E-4 | Modal | While it is open, click the main window | The main window does not respond until the help is closed | |
| E-5 | Scaling | Open it at 100%, 150% and 200% scaling | Text and layout are complete and not clipped at each | |

## 14. High-DPI and multiple monitors

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| D-1 | 100%, 150%, 200% | Run at each scaling setting | The settings window and the default window look the same relative size; text is sharp, not blurry; nothing is clipped or overlapped | |
| D-2 | Move between monitors | Drag the window between monitors with different scaling | Controls, fonts and window size rescale; the layout stays correct | |
| D-3 | Saved layout | Save at 150%; restart at 100% (and the other way round) | The window opens at the same apparent size on either | |
| D-4 | Settings window size | Measure the controls at 100% scaling | The settings window is 150% of the base layout (readable at a glance on a high-DPI monitor); all controls are enlarged equally | |

## 15. Command line

Run from a terminal in the folder with the exe. "Window" means the main window opens.

| ID | Command | Expected | Result |
|----|---------|----------|--------|
| C-1 | `PCDServerStatus --help` (also `-h`, `-?`) | The option list is printed to the terminal; no window; exit code 0 | |
| C-2 | `--help` started from Explorer or a shortcut | The list appears in a message box | |
| C-3 | `--size 200 --font Consolas --text-color 00FF00` | Window opens with that font, size and color | |
| C-4 | `--panel off` | Window opens with the settings window hidden; `--panel on` shows it | |
| C-5 | `--auto-fit --seconds off --hours 24 --met off --local-time` | Each on/off option is applied; `--met` alone means on | |
| C-6 | `--seconds=off`, `--seconds off`, `/seconds off` | All three forms work the same | |
| C-7 | `--launch "2027-03-14 09:30:00" --met-size 60 --gmt-adjust -37` | The values appear in the controls and the display | |
| C-8 | `--ping on --address 127.0.0.1 --interval 5 --online-color 004000 --offline-color 400000` | Ping starts with those values | |
| C-9 | `--x 100 --y 50 --width 900 --height 500 --maximized off` | Window opens at that place and size (size in 96-DPI pixels) | |
| C-10 | `--save-only --size 120` | No window; the INI contains `FontSize=120`; exit code 0 | |
| C-11 | `--save --size 120` | Window opens; the INI was written first | |
| C-12 | `--config mission1.ini` (and `mission1.ini` alone) | Settings come from that file; the Save and Load buttons and shortcuts use that file | |
| C-13 | `--config new.ini --save-only --defaults` | Creates `new.ini` with the default values | |
| C-14 | `--config missing.ini` | "Settings file not found" error; no window; exit code 2 | |
| C-15 | `--config mission1.ini --size 90` | The file is loaded and then the size is overridden | |
| C-16 | `--size 90 --size 120` | The later value (120) wins | |
| C-17 | `--defaults` with an existing INI | Window shows default values, ignoring the INI | |
| C-18 | `--size 5 --bogus --interval x` | All three problems are listed together; no window; exit code 2 | |
| C-19 | Bad values: `--met-size 301`, `--gmt-adjust 1000`, `--hours 13`, `--text-color red`, `--launch "2025-02-30 00:00:00"`, `--address "bad host!"`, `--panel=maybe`, `--size` (no value), two settings files | Each is rejected with a clear message and exit code 2 | |
| C-20 | Path with spaces: `--config "C:\My Files\m.ini"` | Works | |
| C-21 | Relative path from another folder | Resolved from the current folder | |
| C-23 | `--fullscreen`, `--fullscreen off`, `--fullscreen=on`, `--fullscreen=maybe` | On and off forms: the window starts full-screen or normal. The last is rejected with exit code 2. With `--save-only` the INI has `StartFullScreen=1` / `0` | |
| C-22 | `--x 9000 --y 9000 --width 1240 --height 700`, then the same with `--center-offscreen off` | First run: the window opens centered on the nearest monitor. Second run: the window opens at the requested position, off-screen if that is beyond every monitor. `--center-offscreen=maybe` is rejected with exit code 2 | |

### Linux (GTK) front end

Run the same functional cases (sections 3 to 15) with `build-linux/pcdserverstatus`, plus these.
Read "settings file" as `~/.config/PCDServerStatus/PCDServerStatus.ini`.

| ID | Test | Expected | Result |
|----|------|----------|--------|
| L-1 | Start with no settings file | Window opens with the defaults, centered by the window manager | |
| L-2 | Save settings (**S**), quit, start again | The file is created in `~/.config/PCDServerStatus/`; settings and window position come back (X11) | |
| L-3 | `--help` and `--save-only` from a terminal with no display (`DISPLAY=` unset) | Work without opening a window; exit codes 0 / 0 | |
| L-4 | `--config /full/path/x.ini` and a bare `/full/path/x.ini` | Both load that file (a leading `/` is a path) | |
| L-5 | Ping `127.0.0.1`, then an unreachable address | ON-LINE with the online color, then OFF-LINE with the offline color | |
| L-6 | Ping as a normal user on a system without `net.ipv4.ping_group_range` set and without the `ping` command | Ping reports an error rather than crashing (install `iputils-ping`) | |
| L-7 | **F11**, **Esc**, **View ▸ Full Screen**, *Start in full screen* | Same behavior as on Windows (X11 with a window manager) | |
| L-8 | Saved position off-screen (`WindowX=-5000`) with `CenterIfOffScreen=1` / `0` | Centered on the nearest monitor / left where the window manager puts it (X11) | |
| L-9 | Shortcuts **O M : G P S L H +/-** and the mouse wheel | Same as Windows; not active while typing in a text or number box | |
| L-10 | Wayland session | The window opens and works; the saved position is not restored (expected) | |

## 16. Robustness and resource use

| ID | Test | Steps | Expected | Result |
|----|------|-------|----------|--------|
| R-1 | Idle CPU | Leave running 10 minutes with ping on | CPU use stays near zero; memory does not grow | |
| R-2 | Long run | Run for 24 hours | Clock stays correct; no crash; no growth in memory or handles | |
| R-3 | System time change | Change the PC clock or time zone while running | GMT and MET follow the system's UTC time correctly | |
| R-4 | Sleep / resume | Put the PC to sleep and wake it | Clock is correct on wake; ping schedule resumes | |
| R-5 | Rapid input | Hold the **+** key, spin the arrows quickly, drag the window while auto-fit is on | No crash, flicker or stuck state | |
| R-6 | Very long address | Paste 300 characters in the address box | Accepted text is limited; no crash | |
| R-7 | Bad font | Select an unusual or symbol font | Display falls back sensibly; no crash | |
| R-8 | Two instances | Start a second copy | Both run; they share the same INI (last saver wins) | |

## 17. Traceability to the original requirements

| Requirement | Test cases |
|-------------|------------|
| Large centered time, GMT label | G-1 to G-7, A-1 to A-3 |
| Font, size, text and background color controls | A-1 to A-9 |
| Auto-fit when the window is resized | F-1 to F-8 |
| Show or hide seconds; 12/24-hour | G-3 to G-6, K-7 |
| Ping an IPv4 address or host name; on-line / off-line | P-1 to P-7, P-15, P-16 |
| Ping success and failure background colors | P-2, P-3, P-13, P-14 |
| Ping interval and countdown | P-8 to P-12 |
| Save and load the INI file (`[Clock]`, `[Ping]`, `[Application]`) | I-1 to I-11 |
| Mission Elapsed Time and launch time | M-1 to M-9, M-12, M-13 |
| MET size as a percentage of GMT | M-9, F-4, H-1 |
| Leap-second adjustment | M-10, M-11 |
| Keyboard shortcuts, mouse wheel and help screen | K-1 to K-11, H-1 to H-5, E-1 to E-5 |
| High-DPI display | D-1 to D-4, E-5 |
| Start-up off-screen check (center on the nearest monitor; can be disabled) | W-4, W-10 to W-16, C-22 |
| Command-line options | C-1 to C-23 |
| Full-screen mode (F11, View menu, start-up option) | K-14, W-17 to W-25, C-23 |

## 18. Sign-off

| Item | Entry |
|------|-------|
| Build / version tested | |
| Windows version and scaling | |
| Tester and date | |
| Cases passed / failed / N/A | |
| Defects raised | |
| Approved by | |
