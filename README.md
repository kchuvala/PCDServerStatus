# PCDServerStatus

A large-format desktop clock for Windows with a built-in network status monitor.
It shows the current time in a very large font, and (optionally) pings an IPv4
address or host name on a schedule and changes the window background color to show whether
the host is **on-line** or **off-line** — handy for a wall display or a second
monitor.

## Features

- **Big clock** — local time, centered in the window, in any installed font.
- **Font controls** — choose the font, set its size, or turn on **auto-fit** so
  the time always fills the window as you resize it.
- **Colors** — pick the text color and the window background color.
- **Time format** — show or hide seconds; 12-hour (AM/PM) or 24-hour.
- **Ping monitor** — ping a configurable IPv4 address **or host name** and show
  **ON-LINE** (with the round-trip time) or **OFF-LINE**.
- **Status colors** — choose one background color for a successful ping and
  another for a failed one.
- **Ping schedule** — set the interval between pings and watch a countdown to
  the next one; "Ping now" runs one immediately.
- **Settings file** — save everything to an `.ini` file and load it back, or
  save automatically on exit.
- **High-DPI aware** — looks the same size and stays sharp on high-DPI
  displays, and adapts when moved between monitors with different scaling.
- **Single file** — a statically linked `.exe`; no installer or extra DLLs.

## Requirements

- **To run:** Windows 7 or later (any edition). No administrator rights needed.
- **To build:** [MinGW-w64](https://www.mingw-w64.org/) (GCC with C++17 and
  `windres`) and GNU `make`. The easiest route on Windows is
  [MSYS2](https://www.msys2.org/).

## Building

From an MSYS2 **MINGW64** shell:

```bash
pacman -S mingw-w64-x86_64-gcc make     # one-time setup
cd /path/to/PCDServerStatus
make
```

This produces `PCDServerStatus.exe` in the same folder. Other targets:

| Command          | What it does                                                    |
|------------------|-----------------------------------------------------------------|
| `make`           | Optimized build (only rebuilds what changed)                    |
| `make debug`     | Clean rebuild with debug symbols and extra warnings             |
| `make docs`      | Generate Doxygen HTML documentation into `docs/html/` (needs `doxygen`) |
| `make clean`     | Remove the executable and compiled resource                     |
| `make distclean` | `clean`, plus remove `docs/`                                    |
| `make help`      | List the targets                                                |

Cross-compiling from Linux uses the `x86_64-w64-mingw32-` tool prefix by
default; override it with, for example, `make CROSS=i686-w64-mingw32-`.

### Building without MSYS2

If you have `mingw64` amd `windres` installed in Windows, you don't need the whole MSYS2 toolchain.  From a Windows command prompt:

```bash
windres PCDServerStatus.rc -O coff -o PCDServerStatus_res.o

g++ -std=c++17 -O2 -mwindows -static -static-libgcc -static-libstdc++ \
    PCDServerStatus.cpp PCDServerStatus_res.o -o PCDServerStatus.exe \
    -lcomctl32 -lcomdlg32 -lgdi32 -liphlpapi -lws2_32
```

The `windres` step embeds the application icon. If you skip it (and leave
`PCDServerStatus_res.o` off the link line) the program still builds and runs,
but shows the default Windows icon.

## Using the application

Run `PCDServerStatus.exe`. The clock fills the upper part of the window; the
control panel is along the bottom. The control panel (both group boxes, every control and its text) is drawn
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
| **Background**         | Normal window background color.                                 |
| **Show seconds**       | Show or hide the seconds.                                       |
| **12-hour / 24-hour**  | Choose AM/PM or 24-hour time.                                   |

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

### Buttons and menus

- **Save settings / Load settings** write and read the settings file.
- **File ▸ Save Settings on Exit** saves automatically when the window closes.
- **View ▸ Show Controls** hides or shows the control panel, leaving just the
  clock — useful for a clean display. Your choice is remembered in the
  settings file.

## How the ping works

The monitor first resolves a host name to an IPv4 address (on every ping, so DNS
changes are picked up), then sends an ICMP echo request ("ping") from a
background thread with a 3-second timeout, so a slow or unreachable host never freezes the window. It
uses the standard Windows ICMP API, so it does not need administrator rights.

Keep in mind that **OFF-LINE means "no reply was received"**. Some hosts and
firewalls deliberately ignore ping, so a machine that is up can still show as
off-line; pick a target that is known to answer pings. A name that cannot be
resolved shows `OFF-LINE (host not found)`. `0.0.0.0` and text that is neither
an IPv4 address nor a valid host name are reported as `INVALID HOST`.

Host names may use letters, digits, hyphens and underscores in dot-separated
labels (up to 253 characters in all). Only ASCII names are accepted; enter
internationalized names in their `xn--` (punycode) form. Only IPv4 results are
used.

## Settings file

Settings are stored in **`PCDServerStatus.ini`**, in the same folder as the
`.exe`, and are loaded automatically at start-up if the file exists. Use
**Save settings** (or *Save Settings on Exit*) to write it.

```ini
[Clock]
FontName=Arial
FontSize=160
AutoFit=0
ShowSeconds=1
Use24Hour=0
TextColor=#FFFFFF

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
```

| Section         | Keys                                                                                   |
|-----------------|----------------------------------------------------------------------------------------|
| `[Clock]`       | `FontName`, `FontSize`, `AutoFit`, `ShowSeconds`, `Use24Hour`, `TextColor`             |
| `[Ping]`        | `Enabled`, `Address` (IPv4 address or host name), `IntervalSeconds`, `OnlineColor`, `OfflineColor` |
| `[Application]` | `BackgroundColor`, window position/size (`WindowX/Y/Width/Height/DPI`), `Maximized`, `ShowControls`, `SaveOnExit` |

Notes:

- Colors are written as `#RRGGBB`. Yes/no values are `1`/`0`.
- Missing or invalid keys fall back to the defaults, and numbers are clamped to
  their valid ranges, so the file can be edited by hand safely.
- `FontSize` is in 100%-scale pixels, so the same value looks the same on any
  display. The window size is stored together with the DPI it was saved at
  (`WindowDPI`) and converted when loaded. Files from older versions without
  `WindowDPI` are treated as 100% scaling.

## Project files

| File                     | Purpose                                              |
|--------------------------|------------------------------------------------------|
| `PCDServerStatus.cpp`    | Application source (Doxygen-documented)              |
| `PCDServerStatus.rc`     | Resource script that embeds the icon                 |
| `PCDServerStatus.ico`    | Application icon (a cartoon alarm clock)             |
| `Makefile`               | Build rules                                          |
| `PCDServerStatus.ini`    | Created on first save; not part of the source        |

## Source documentation

The source uses Doxygen-style comments throughout. Run `make docs` and open
`docs/html/index.html`.
