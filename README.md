<!-- @cond GITHUB_ONLY
-->
<img src="doc/images/pss_splash.png" alt="PCDServerStatus Project" width="800">
<!-- @endcond
-->

# PCDServerStatus
<!-- @cond GITHUB_ONLY
-->
[![GitHub release (latest by date)](https://img.shields.io/github/v/release/kchuvala/PCDServerStatus?include_prereleases)](https://github.com/kchuvala/PCDServerStatus/releases/latest)
<!-- @endcond
-->

A large-format "GMT" clock for Windows (and, with a separate GTK front end, Linux) with a very simple built-in network status monitor.
It shows the current time in a large font, and (optionally) pings an IPv4
address or host name on a schedule and changes the window background color to show whether
the host is **on-line** or **off-line** — handy for a wall display or a second
monitor.  

The idea for this came from a crew office request for the new PCD System "server" for Artemis III.  

**THIS IS NOT THAT PROJECT**; IT IS BEING CONSTRUCTED BY REAL PROGRAMMERS! :)

This project is a way for me to implement a simple requirements set in ming-w, as our team at work is transitioning a number of Windows projects to that compiler.  

## Features

- **Big clock** - GMT or local system time, centered in the window, in any installed font.
- **Mission Elapsed Time** — `T+DDD:HH:MM:SS` since a configurable launch
  date/time (entered in GMT). Before launch it counts down as `T-DDD:HH:MM:SS`.
  MET is optional, and can be completely hidden.
- **Font controls** — choose the font and the GMT/local time size, and set the MET size as
  a percentage of the GMT size (100% = the same size, 50% = half), or turn on
  **auto-fit** so both fill the window as you resize it, always keeping that proportion.
- **Colors** — pick the text color, the colon / "T+" color and the window background color.
- **Time format** — show or hide seconds (on both the GMT time and the MET); 12-hour (AM/PM) or 24-hour for the GMT time.
- **Ping monitor** — ping a configurable IPv4 address **or host name** and show
  **ON-LINE** (with the round-trip time) or **OFF-LINE**.
- **Status colors** - choose one background color for a successful ping and
  another for a failed one.
- **Ping schedule** - set the interval between pings and watch a countdown to
  the next one; "Ping now" runs one immediately.
- **Settings file** - save everything to an `.ini` file and load it back, or
  save automatically on exit.
- **Full-screen mode** - press **F11** (or View ▸ Full Screen) to hide the title bar, menu and settings
  window and let the time display cover the whole monitor; press F11 again to go back. It can also be the start-up state.
- **Start-up placement** - if the saved window position is off-screen (for example a monitor was
  unplugged), the window opens centered on the nearest monitor; this check can be turned off.
- **High-DPI aware** - looks the same size and stays sharp on high-DPI
  displays, and adapts when moved between monitors with different scaling.
- **Single file** - this produces a statically linked `.exe`; no installer or extra DLLs are required.

## Requirements

- **To run:** Windows 7 or later (any edition). No administrator rights needed.
- **To build:** [MinGW-w64](https://www.mingw-w64.org/) (GCC with C++17 and `windres`) and GNU `make`. 
   [MSYS2](https://www.msys2.org/) is a ming-w dev environment that works great for this.  I also use WSL 2 (Debian) 
   to cross-compile Windows apps.

## Building

The source is split into a portable **core** (`core/`: settings, command line, time and ping logic), the
**Windows front end** (`src/`, Win32) and a **Linux front end** (`gtk/`, GTK 3). The Windows build is described
first; see *Building and installing on Linux* further down for the Linux version.

From an MSYS2 **MINGW64** shell:

```bash
pacman -S mingw-w64-x86_64-gcc make  # Required only once!
cd /path/to/PCDServerStatus
make
```

From WSL 2 (Debian):

```bash
sudo apt update
sudo apt install g++-mingw-w64
cd /path/to/PCDServerStatus
make
```

Either route should produce `PCDServerStatus.exe` in the `build/` folder. Make targets include:

| Command          | What it does                                                    |
|------------------|-----------------------------------------------------------------|
| `make`           | Optimized build (only rebuilds what changed)                    |
| `make debug`     | Clean rebuild with debug symbols and extra warnings             |
| `make test`      | Build and run the unit tests (`tests/test_logic.cpp`)           |
| `make docs`      | Generate Doxygen HTML documentation into `build/docs/html/` (needs `doxygen`) |
| `make chm`       | Generate PCDServerStatus.chm into `docs` (needs `doxygen` and `hhc.exe`) |
| `make linux`     | Native Linux build of the GTK front end (see below)             |
| `make test-linux`| Build and run the unit tests natively on Linux                  |
| `make install`, `make deb` | Install on Linux, or build a quick Debian package (see below) |
| `make clean`     | Remove the executables and compiled objects                     |
| `make distclean` | `clean`, plus remove old `docs/`                                  |
| `make help`      | List the targets                                                |

Cross-compiling from Linux uses the `x86_64-w64-mingw32-` tool prefix by
default; override it with, for example, `make CROSS=i686-w64-mingw32-`.
To run the tests there under Wine: `make test TEST_RUN=wine64` (not fully tested).

## Building and installing on Linux

The Linux version is a separate, small GTK 3 front end (`gtk/`) that shares the portable core in `core/` with the
Windows version. It looks and behaves the same: same display, same settings panel, same shortcuts (including **F11**
and **Esc**), same command-line options and the same settings file keys.

**To build** (Debian, Ubuntu and derivatives such as Xubuntu or Kubuntu; the package names differ on other distributions):

```bash
sudo apt install g++ make pkg-config libgtk-3-dev
make linux          # produces build-linux/pcdserverstatus
make test-linux     # optional: run the unit tests natively
```

**To install:**

| Method | Command |
|--------|---------|
| Debian package (recommended on Debian, Ubuntu, Mint ...) | `make deb`, then `sudo apt install ./build-linux/pcdserverstatus_*.deb`. It installs the program, a menu entry and the icon, and pulls in GTK 3 if it is missing. Works the same on XFCE, KDE, GNOME and others. |
| Debian package, the standard way | `sudo apt install debhelper pkgconf libgtk-3-dev`, then `dpkg-buildpackage -us -uc -b` in the project folder. The `.deb` is written to the parent folder. The `debian/` folder holds the control, changelog, copyright and rules files and a manual page; the unit tests run during the build, and the package gets the Debian hardening flags and dependencies worked out automatically. Use `dpkg-buildpackage -S -us -uc` for a source package. |
| Any distribution, from source | `sudo make install` (to `/usr/local`; use `PREFIX=/usr` or `DESTDIR=...` to change this). `sudo make uninstall` removes it. |
| Without installing | Run `build-linux/pcdserverstatus` directly. |

Linux notes:

- **Settings file:** `~/.config/PCDServerStatus/PCDServerStatus.ini` (or under `$XDG_CONFIG_HOME`), created on the first
  save. `--config FILE` (or a bare file name) uses another file. A leading `/` is a file path on Linux, not an option
  (the Windows-style `/option` is not accepted).
- **Ping:** uses an unprivileged ICMP socket where the system allows it, then a raw socket, and otherwise runs the
  system `ping` command (package `iputils-ping`). If pings always fail on a minimal system, install `iputils-ping`.
- **Wayland:** applications cannot position their own windows, so the saved window position is not restored and
  the *center if off-screen* check has no effect there. On X11 (and XWayland) both work. Full-screen mode needs a window manager.
- Local time uses the system time zone. Unlike on Windows, text is handled as UTF-8.
- **Differences from Windows:** the color pickers are GTK's, and the program's window icon comes from the installed
  icon (or `pcdserverstatus.png` next to the program).

## Using the application

New to the program? Start with the [User's Guide](doc/users-guide.md); this section is the full reference.

Run `PCDServerStatus.exe`. The main clock and option MET fill the upper part of the window; the
control panel is along the bottom if configured to be displayed. 

![PCDServerStatus main window, showing the clock, ping status line and control panel](doc/images/pss_display.png)

The control panel (both group boxes, every control and its text) is drawn
50% larger than the standard Windows size for readability, on top of the
normal DPI scaling; change `UI_ZOOM_PCT` in the source to adjust this. The
default window is 1240 × 700 to fit it.

### Clock controls

| Control                | Description                                                     |
|------------------------|-----------------------------------------------------------------|
| **Font**               | Typeface used for the time.                                     |
| **Size**               | Font height in pixels (8–2000). Disabled while auto-fit is on.  |
| **Auto-fit to window** | Keeps the time as large as will fit as the window is resized.   |
| **Text color**         | Color of the time (opens the Windows color chooser).            |
| **Colon color**        | Color of the colons and the MET "T+" / "T-" prefix (default: 80% white). |
| **Background**         | Normal window background color.                                 |
| **Show seconds**       | Show or hide the seconds on both the GMT time and the MET.      |
| **Start in full screen** | Start the program in full-screen mode (see *Full-screen mode* below). Takes effect the next time it starts; use **F11** to switch while it is running. |
| **Show local time instead of GMT** | The main clock shows the PC's local time, captioned `LOCAL`, instead of GMT. The MET always stays on GMT, and the GMT adjustment applies to GMT only. |
| **12-hour / 24-hour**  | Choose AM/PM or 24-hour time.                                   |

### Mission Elapsed Time controls

| Control                | Description                                                     |
|------------------------|-----------------------------------------------------------------|
| **Show MET**           | Show or hide the MET line.                                      |
| **MET size**           | MET font size as a percentage of the GMT size, 10–300% (default 100% = same size). Applies to the MET label too, and also in auto-fit mode. |
| **GMT adj (s)**        | Seconds added to the real GMT, -999 to +999 (negative subtracts; default 0). For matching GMT clocks that do not account for leap seconds. The same adjusted time drives the MET, so the two displays always agree. |
| **Launch (GMT)**       | Launch date and time, in GMT. Click a field (year, month, day, hour, minute, second) and type or use the arrow keys. |

The MET is `now (GMT) − launch`, shown as `T+DDD:HH:MM:SS` (days, hours,
minutes, seconds; with **Show seconds** off the MET is `T+DDD:HH:MM`). A launch time in the future gives a countdown, `T-DDD:HH:MM:SS`,
which reaches `T-000:00:00:00` at launch and then continues as `T+`. Both lines
use the **Text color**.

### Ping controls

| Control                | Description                                                     |
|------------------------|-----------------------------------------------------------------|
| **Host / IPv4**        | IPv4 address or host name to ping (default `8.8.8.8`).          |
| **Enable ping**        | Turns the ping monitor on or off.                               |
| **Interval (sec)**     | Seconds between pings (1–86400; default 30).                    |
| **Ping now**           | Runs a ping immediately.                                        |
| **Online bg**          | Window background after a successful ping.                      |
| **Offline bg**         | Window background after a failed ping.                          |

While ping is enabled, a line under the clock shows the target, the result
(`ON-LINE (12 ms)`, `OFF-LINE`, `OFF-LINE (host not found)`, `INVALID HOST`,
or `checking...`) and a countdown (`Next ping in 0:27`). For a host name the
resolved address is shown in brackets, e.g. `Ping example.com [93.184.216.34]`.
The same status and countdown also appear in the control panel. Changing the
address pings the new one shortly afterwards.

### Keyboard and mouse shortcuts

| Key         | Action                                                        |
|-------------|---------------------------------------------------------------|
| **O** / **o** | Show or hide the settings panel                             |
| **+**       | Increase the MET size by 5 percentage points (up to 300%)     |
| **-**       | Decrease the MET size by 5 percentage points (down to 10%)    |
| **S** / **s** | Save settings to the configuration file                     |
| **L** / **l** | Load settings from the configuration file                   |
| **P** / **p** | Ping now                                                    |
| **G** / **g** | Switch the main clock between local time and GMT (same as **Show local time instead of GMT**) |
| **M** / **m** | Show or hide the MET (same as the **Show MET** check box)    |
| **:** / **;** | Show or hide seconds (same as the **Show seconds** check box) |
| **Mouse wheel** | Scale the MET display: wheel up increases, wheel down decreases the MET size by 5 percentage points per notch (hold **Ctrl** for 1-point steps) |
| **F11**     | Switch full-screen mode on or off (same as **View ▸ Full Screen**) |
| **Esc**     | Leave full-screen mode (no effect in the normal window)       |
| **H** / **h** / **?** / **F1** | Show the help screen (this list of shortcuts)   |

The shortcuts work whenever the window has the keyboard focus, except while you
are typing in a text box, drop-down list or the launch date/time field (so
typing a host name or a number is unaffected); **F1** works everywhere. The help
screen closes with Esc, Enter, F1, H, ? or its OK button, and is also available
from the **Help ▸ Keyboard Shortcuts** menu. The unshifted `=` key also
increases the MET size, so `+` works without holding Shift. Click the clock
display or a button first if a text box has the focus. The mouse wheel works
with the pointer anywhere in the window (while the font list is open it scrolls
the list instead) and is limited to 10–300% like the MET size box.

### Buttons and menus

- **Save settings / Load settings** write and read the settings file.
- **File ▸ Save Settings on Exit** saves automatically when the window closes.
- **File ▸ Center Window if Off-screen at Start-up** turns the start-up position check on or off
  (see *Start-up placement* below); it takes effect the next time the program starts.
- **View ▸ Full Screen** (F11) switches full-screen mode on and off.
- **Help ▸ User's Guide** opens the rendered guide in your web browser. On Windows the guide is built into `PCDServerStatus.exe` (from
  `doc/users-guide.html`), so the program stays a single file: the page is written to `%TEMP%\PCDServerStatus\users-guide.html`
  and opened from there. Run `make guide` and rebuild after editing `doc/users-guide.md`. The Linux package installs it under `/usr/share/doc/pcdserverstatus/`.
- **Help ▸ About** shows the program icon, version, author and license.
- **View ▸ Settings...** hides or shows the control panel, leaving just the
  clock — useful for a clean display. Your choice is remembered in the
  settings file.

## About the ping function...

On real spacecraft we would ascertain "on-line" status via more reliable methods, most likely via 
the avionics/flight software system's telemetry stream.  This app, though, as a simple prototype 
(at best), doesn't know anything about vehicle telemetry, so an ICMP ping is a convenient stand-in,
and perhaps makes this useful for non-spaceflight applications.

If configured to ping a hostname, the app first resolves that name to an IPv4 address (on every ping, 
so DNS changes are picked up), then sends an ICMP echo request ("ping") with a 3-second timeout from a background
thread (so a slow or unreachable host never freezes the window). It uses the standard Windows ICMP API, 
which does not require administrator rights (and hence, no UAC!)

Note: **OFF-LINE only means "no reply was received"**. Some hosts and firewalls deliberately ignore ping, so a machine
that is up can still show as off-line; you should pick a target that is known to answer pings. A name that cannot 
be resolved shows `OFF-LINE (host not found)`. `0.0.0.0` and text that is neither an IPv4 address nor a valid 
hostname are reported as `INVALID HOST`.

Host names may use letters, digits, hyphens and underscores in dot-separated
labels (up to 253 characters in all). Only ASCII names are accepted; enter
internationalized names in their `xn--` (punycode) form. Only IPv4 results are
used.

N.B.: If we were going to run this during a real Artemis mission, the 3-second timeout would be far too short; 
it takes nearly 3 seconds for *light* to travel to the moon and back!  I might even make that a
configurable parameter in a future release.  Who knows, maybe this could be useful in a training, sim, 
or demo environemnt.

## Settings file

Settings are stored in **`PCDServerStatus.ini`**, in the same folder as the
`.exe` (on Linux: `~/.config/PCDServerStatus/PCDServerStatus.ini`), and are loaded automatically at start-up if the file exists. Use
**Save settings** (or *Save Settings on Exit*) to write it.

```ini
[Clock]
FontName=Arial
FontSize=100
ShowMET=1
METScalePercent=100
GMTAdjustSeconds=0
LaunchTime=2026-01-01 00:00:00
AutoFit=0
ShowSeconds=1
LocalTime=0
Use24Hour=0
TextColor=#FFFFFF
SeparatorColor=#CCCCCC

[Ping]
Enabled=0
Address=8.8.8.8
IntervalSeconds=30
OnlineColor=#006400
OfflineColor=#8B0000

[Application]
BackgroundColor=#000000
WindowX=100
WindowY=100
WindowWidth=960
WindowHeight=560
WindowDPI=96
Maximized=0
ShowControls=1
SaveOnExit=0
CenterIfOffScreen=1
StartFullScreen=0
```

| Section         | Keys                                                                                   |
|-----------------|----------------------------------------------------------------------------------------|
| `[Clock]`       | `FontName`, `FontSize`, `ShowMET`, `METScalePercent`, `GMTAdjustSeconds`, `LaunchTime` (GMT), `AutoFit`, `ShowSeconds`, `LocalTime`, `Use24Hour`, `TextColor`, `SeparatorColor` |
| `[Ping]`        | `Enabled`, `Address` (IPv4 address or host name), `IntervalSeconds`, `OnlineColor`, `OfflineColor` |
| `[Application]` | `BackgroundColor`, window position/size (`WindowX/Y/Width/Height/DPI`), `Maximized`, `ShowControls`, `SaveOnExit`, `CenterIfOffScreen`, `StartFullScreen` |

Notes:

- `LaunchTime` is `YYYY-MM-DD HH:MM:SS` in GMT. `YYYY-MM-DD` and
  `YYYY-MM-DD HH:MM` are also accepted, and a trailing `GMT`/`UTC`/`Z` is
  ignored; an invalid date (for example February 30) is ignored and the previous
  value kept.
- Settings files from earlier versions still load; the new keys take their
  defaults (a leftover `METFontSize` key is ignored).
- Colors are written as `#RRGGBB`. Yes/no values are `1`/`0`.
- Missing or invalid keys fall back to the defaults, and numbers are clamped to
  their valid ranges, so the file can be edited by hand safely.
- `FontSize` is in 100%-scale pixels, so the same value looks the same on any
  display. The window size is stored together with the DPI it was saved at
  (`WindowDPI`) and converted when loaded. Files from older versions without
  `WindowDPI` are treated as 100% scaling.

## Project files

| File                        | Purpose                                                        |
|-----------------------------|----------------------------------------------------------------|
| `core/` | **Portable core**, shared by both front ends: |
| `core/platform.h/.cpp`      | Windows headers on Windows; type and time shims on Linux       |
| `core/settings.h/.cpp`      | `Settings` structure, defaults, INI load/save                  |
| `core/inifile.cpp`          | INI file reading and writing on Linux (UTF-8)                  |
| `core/timefmt.h/.cpp`       | GMT / MET / countdown formatting and launch-time parsing (pure) |
| `core/clocktext.h/.cpp`     | The clock texts and the current background color               |
| `core/address.h/.cpp`       | IPv4 / host-name validation and classification (pure)          |
| `core/pingstate.h/.cpp`     | Ping state, schedule, status and countdown text                |
| `core/cmdline.h/.cpp`       | Command-line option parsing and usage text (pure)              |
| `core/startup.h/.cpp`       | Start-up settings: defaults, settings file, command line       |
| `core/placement.h/.cpp`     | Window placement geometry for the start-up check (pure)        |
| `core/helptext.h/.cpp`      | The list of shortcuts shown on the help screen                 |
| `core/textconv.h/.cpp`      | UTF-8 conversion (Linux)                                       |
| `src/` | **Windows front end** (Win32): |
| `src/main.cpp`              | `WinMain`, main window procedure, timer tick, save/load actions |
| `src/common.h`              | Windows UI constants, control and menu IDs                     |
| `src/winsettings.cpp`       | Windows INI access and window-state capture                    |
| `src/ping.h/.cpp`           | ICMP ping worker thread                                        |
| `src/display.h/.cpp`        | Clock painting, fonts, auto-fit                                |
| `src/panel.h/.cpp`          | Settings panel: control creation, layout, syncing              |
| `src/input.h/.cpp`          | Keyboard shortcuts and mouse-wheel handling                    |
| `src/help.h/.cpp`           | Help screen                                                    |
| `src/about.cpp`             | Help > User's Guide and Help > About                           |
| `debian/`                   | Debian packaging (`control`, `changelog`, `copyright`, `rules`, manual page) for `dpkg-buildpackage` |
| `doc/users-guide.html`      | The user's guide as one web page (generated from `users-guide.md` with `make guide`; commit it after editing the guide) |
| `src/dpi.h/.cpp`            | DPI awareness and scaling helpers                              |
| `gtk/` | **Linux front end** (GTK 3): |
| `gtk/gtk_main.cpp`          | `main`, main window, menus, shortcuts, full-screen, placement  |
| `gtk/gtk_display.cpp`       | Clock painting (Cairo / Pango), auto-fit                       |
| `gtk/gtk_panel.cpp`         | Settings panel                                                 |
| `gtk/gtk_ping.cpp`          | Ping worker thread (ICMP socket or the `ping` command)         |
| `gtk/gtk_help.cpp`          | Help window                                                    |
| `gtk/pcdserverstatus.desktop` | Desktop menu entry                                           |
| `res/pcdserverstatus.png`   | Application icon for Linux                                     |
| `res/PCDServerStatus.rc`    | Resource script that embeds the icon                           |
| `res/PCDServerStatus.ico`   | Application icon (a cartoon alarm clock)                       |
| `tests/test_logic.cpp`      | Unit tests for the core (`make test`, `make test-linux`)       |
| `TESTPLAN.md`               | Test plan: automated and manual test cases                     |
| `Doxyfile.chm`              | Doxygen settings for the `.chm` help file (`make chm`)         |
| `Makefile`                  | Build rules (objects go to `build/obj/`)                      |
| `PCDServerStatus.ini`       | Created on first save; not part of the source                  |

### Full-screen mode

**F11** (or **View ▸ Full Screen**) switches full-screen mode on and off. In full-screen mode the title
bar, borders and menu are removed, the settings window is hidden, and the window covers the whole
monitor it was on, so the time display fills the screen (turn on **Auto-fit to window** to make the
text fill it too). Press **F11** again, or **Esc**, to return to the previous window, including its position,
size and maximized state. The settings window keeps its On/Off choice while it is hidden, and the
**O** key is ignored in full-screen mode. The other shortcuts, the mouse wheel and the ping monitor
keep working. Saving the settings while in full-screen mode stores the normal window position, not the
full-screen one.

To start in full-screen mode, tick **Start in full screen** in the settings window and save, set
`StartFullScreen=1` in the settings file, or use `--fullscreen` on the command line. The window
goes full-screen on the monitor where it would have opened.

### Start-up placement

At start-up the saved window position is checked against the monitors that are connected now. If the
title bar cannot be reached on any monitor (for example the window was saved on a second monitor that
has since been unplugged, or the screen resolution was lowered), the window is moved to the center of
the work area of the monitor nearest to where it was saved. With several monitors, the nearest monitor is
chosen, not always the primary one. A window larger than that monitor is reduced to fit. A window whose
title bar is still visible is left where it was saved. Set `CenterIfOffScreen=0` (or use the menu item
or `--center-offscreen off`) to skip the check and always use the saved position.

## Command-line options

Every setting can be given on the command line, so the program can be started
in a known state from a shortcut or a script. Start it with `--help` to list the
options (they are printed to the terminal if you start it from one, otherwise
shown in a message box).

```
PCDServerStatus [options] [settings-file]
```

Options are written `--name value` or `--name=value` (`/name` also works, and
names are not case sensitive). On/off options take an optional `on`, `off`,
`true`, `false`, `yes`, `no`, `1` or `0`; with no value they mean *on*.

**How the settings are built up**, in this order:

1. the built-in defaults;
2. the settings file: `PCDServerStatus.ini` next to the program, or the file named
   with `--config FILE` (a bare file name on the command line means the same).
   `--defaults` skips this step;
3. the individual options, in the order given (a later option overrides an earlier one).

`--save` then writes the result to the settings file (the `--config` file if one
was named) and the program runs; `--save-only` writes the file and exits without
opening a window. The file is written in the same format as **Save settings**.
If a named settings file does not exist, the program stops with an error unless
`--save` or `--save-only` is given, in which case the file is created.

| Option | Setting |
|--------|---------|
| `--help`, `-h`, `-?` | Show the list of options and exit |
| `--config FILE`, `-c FILE` | Use FILE as the settings file |
| `--defaults` | Ignore any existing settings file |
| `--save` / `--save-only` | Write the settings file (and run / and exit) |
| `--font NAME`, `--size PIXELS` | Font and GMT size (8-2000, in 96-DPI pixels) |
| `--auto-fit [on\|off]` | Fit the text to the window |
| `--seconds [on\|off]`, `--hours 12\|24` | Seconds, and 12- or 24-hour time |
| `--local-time [on\|off]` | Show the local system time instead of GMT |
| `--text-color RRGGBB`, `--colon-color RRGGBB`, `--bg-color RRGGBB` | Colors (hex; `#` optional) |
| `--met [on\|off]` | Show the MET |
| `--launch "YYYY-MM-DD HH:MM:SS"` | Launch date and time (GMT) |
| `--met-size PERCENT` | MET size as a percentage of the GMT size (10-300) |
| `--gmt-adjust SECONDS` | Seconds added to the real GMT (-999 to 999) |
| `--ping [on\|off]`, `--address HOST`, `--interval SECONDS` | Ping monitor |
| `--online-color RRGGBB`, `--offline-color RRGGBB` | Ping background colors |
| `--panel [on\|off]` | Show the settings window (control panel) at start-up |
| `--fullscreen [on\|off]` | Start in full-screen mode (no title bar, menu or settings window) |
| `--save-on-exit [on\|off]` | Save the settings automatically on exit |
| `--center-offscreen [on\|off]` | At start-up, move an off-screen window to the center of the nearest monitor (default on) |
| `--maximized [on\|off]`, `--x N`, `--y N`, `--width N`, `--height N` | Window state, position and size (size in 96-DPI pixels) |

Mistakes (an unknown option, a value out of range, a bad color or host name) are
all reported together, and the program exits with status 2 without starting.

Examples:

```
PCDServerStatus --panel off --auto-fit --ping on --address 10.0.0.5
PCDServerStatus --config mission1.ini
PCDServerStatus --launch "2027-03-14 09:30:00" --met-size 60 --save-only
```

## Design overview

The program is a single Win32 GUI process split into small modules. Each module
owns one piece of state or one job, and only the Windows-independent logic is
kept free of global state so that it can be unit-tested.

| Module | Responsibility | State it owns |
|--------|----------------|---------------|
| [main.cpp](src/main.cpp) | `WinMain`, main window procedure, 250 ms timer tick, save/load actions | window placement bookkeeping |
| [settings](src/settings.h) | The `Settings` structure, defaults, INI load/save | the one global `Settings g` |
| [timefmt](src/timefmt.h) | GMT, MET and countdown text, launch-time parsing | none (pure; the time is passed in) |
| [address](src/address.h) | IPv4 / host-name validation and classification | none (pure) |
| [ping](src/ping.h) | ICMP echo on a worker thread, schedule, status text | ping state, schedule, resolved address |
| [display](src/display.h) | Painting the GMT/MET stack, fonts, auto-fit | none besides a "fit changed" flag |
| [panel](src/panel.h) | Control creation, layout, syncing controls with settings | control handles, GUI font |
| [cmdline](src/cmdline.h) | Command-line options for every setting, `--config`, `--save` | none (pure; works on a `Settings` it is given) |
| [input](src/input.h) | Keyboard shortcuts and mouse wheel | none |
| [help](src/help.h) | The help screen | none |
| [placement](src/placement.h) | Start-up off-screen check: reachability and centering geometry | none (pure; monitor areas are passed in) |
| [dpi](src/dpi.h) | DPI awareness and scaling helpers | current DPI |

Dependencies point one way: `main` uses everything; `panel`, `display`, `input`
and `ping` use `settings`; `settings` and `ping` use the pure modules; the pure
modules (`timefmt`, `address`) use nothing but the Windows time types.
[common.h](src/common.h) holds the constants and control/menu IDs shared by all.

### Data flow

1. **Settings are the single source of truth.** Controls write into `g` when the
   user changes them, and `SyncControlsFromSettings()` writes `g` back into the
   controls after a load. A guard flag (`g_updating`) stops the program's own
   control updates from being treated as user input.
2. **A 250 ms timer drives everything.** Each tick starts a ping if one is due,
   builds the GMT text, MET text, countdown and status text, and repaints only if
   that combined text changed since the last tick.
3. **Painting is double-buffered.** The display is drawn into a memory bitmap and
   copied to the window, clipped to the display area so the ping background color
   can never reach the control panel.

### Ping threading

The ICMP call and the host-name lookup can block for seconds, so they run on a
short-lived worker thread. The thread gets a copy of the host text and a
*generation number* and reports back with a `WM_PING_DONE` message carrying a
heap-allocated result. The window procedure accepts the result only if the
generation still matches; changing the address or toggling ping bumps the
generation, so a late reply for an old target is discarded. Only one ping is in
flight at a time, and the next one is scheduled from the moment a result arrives.
Host names are resolved to IPv4 before every ping, so a changed DNS entry is
picked up.

### Time and MET

The GMT time comes from `GetSystemTime()`. The MET is computed with 64-bit
`FILETIME` arithmetic as the difference between now and the launch time, so it is
immune to month lengths and leap years. Before launch the difference is negative
and is shown as a countdown; with seconds hidden it is rounded **up** to the
minute so the display never shows a countdown that has already finished.
Because the formatting functions take the current time as an argument, the unit
tests can check exact values.

### Auto-fit

With auto-fit on, the display finds the largest GMT size *s* for which every
line fits the width and the whole stack (captions, times and the gap between
them) fits the height. The MET is always *s* x MET-percent, so the proportion
between the two is preserved at every window size. The search is a binary search
over the allowed font-size range, measuring the real text with the selected font.
The resulting size is written back to the settings so it is saved and shown in
the size box.

### High-DPI

All dimensions are written for 96 DPI and converted with `Scale()` (the clock
display) or `UiScale()` (the control panel, which is also enlarged by
`UI_ZOOM_PCT`, 150%). The program is per-monitor DPI aware: when the window moves
to a monitor with a different scaling, the panel, fonts and window size are
rebuilt for the new DPI. The font size is stored in 96-DPI pixels and the window
size is stored with the DPI it was saved at, so a saved layout looks the same
everywhere.

### Input handling

Keyboard shortcuts are taken from `WM_CHAR` in the message loop, after
`TranslateMessage`, so they work whichever child control has focus, and are
ignored while the focus is in a text box, drop-down or date/time field. F1 and
the mouse wheel are handled in the same place. The help screen is a small owned
modal window with its own message loop.

## Source documentation

The source uses Doxygen-style comments throughout; every file, function,
constant, enum, structure and global variable is documented. This README is the
main page of the generated documentation, and the modules are also available as
groups (see *Modules* in the generated pages). Run `make docs` and open
`build/docs/html/index.html`. `make chm` builds the same documentation as a Windows
help file, `build/chm/html/PCDServerStatus.chm`, using `Doxyfile.chm`; it needs
[HTML Help Workshop](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/htmlhelp/microsoft-html-help-downloads)
(`hhc.exe`), and `HHC_LOCATION` in `Doxyfile.chm` must point to it. The test plan is in [TESTPLAN.md](TESTPLAN.md). If Graphviz (`dot`) is installed, the pages also contain
include, call and caller graphs.
