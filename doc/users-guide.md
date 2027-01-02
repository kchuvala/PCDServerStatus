# PCDServerStatus User's Guide

This guide explains how to **use** PCDServerStatus: what you see on the screen, how to set it up for
your display, and how to get the most out of it. It does not cover building the program or how it works
inside; for that see the main page (the README) and the design notes.

![The PCDServerStatus window: the clock on top, the ping status line, and the settings panel below](images/pss_display.png)

## 1. What it does

PCDServerStatus turns a PC or a spare monitor into a large, easy-to-read status display:

- a **big clock** showing GMT (or your PC's local time);
- an optional **Mission Elapsed Time (MET)** clock that counts up from a launch time, or counts down to it;
- an optional **ping monitor** that checks whether a computer or server answers, and changes the **background
  color** of the whole window to show the result: one color when the host is on-line, another when it is off-line.

Because the color changes across the whole window, you can tell the state of a server from across the room.

## 2. Starting the program

- **Windows:** double-click `PCDServerStatus.exe`. There is nothing to install.
- **Linux:** start **PCDServerStatus** from the applications menu after installing the package, or run
  `pcdserverstatus` from a terminal inside your desktop session.

The first time you start it, it opens with the built-in defaults. Anything you change can be saved (section 8) so
the program comes back the way you left it.

## 3. The main window

| Part | What it shows |
|------|---------------|
| **Clock** (large, top) | The time in a large font. Hours, minutes and (optionally) seconds, with a small caption (`GMT` or `LOCAL`). |
| **MET** (below the time, optional) | `T+DDD:HH:MM:SS` since the launch time, or `T-DDD:HH:MM:SS` counting down before it. |
| **Status line** (under the clock, when ping is on) | The target and result, for example `Ping example.com [93.184.216.34]: ON-LINE (12 ms)`, followed by a countdown such as `Next ping in 0:27`. |
| **Settings panel** (bottom) | Every setting, in three groups: Clock, Ping and Mission Elapsed Time. It can be hidden (see *Hiding the panel*). |
| **Menus** | **File**, **View** and **Help**. |

The window background is the normal **Background** color until the first ping result arrives. After that it is the
**Online bg** or **Offline bg** color, whichever matches the latest result.

## 4. Common tasks

### Show the time you want

1. In the **Clock** group, choose **12-hour** or **24-hour**.
2. Tick or untick **Show seconds**.
3. To show your PC's own time instead of GMT, tick **Show local time instead of GMT** (or press **G**). The
   caption changes to `LOCAL`. The MET always stays on GMT.

If your GMT source differs from the PC's clock by a few seconds (for example, because of leap seconds), enter the
difference in **GMT adj (s)** (−999 to +999). The MET uses the same adjusted time, so the two always agree.

### Make the clock fill the window

Tick **Auto-fit to window**. The text grows and shrinks as you resize the window, always filling as much as it can.
With auto-fit off, set **Size** (in pixels) yourself. You can also choose the **Font** and the **Text color**,
**Colon color** and **Background** colors. Click a color button to pick a color.

### Track Mission Elapsed Time

1. Tick **Show MET** (or press **M**).
2. Enter the launch date and time in **Launch (GMT)**. Click a field (year, month, day, hour, minute or second) and
   type, or use the up and down arrow keys. The launch time is always in **GMT**, not local time.
3. Adjust **MET size** to make the MET larger or smaller than the time: 100% is the same size, 50% is half.

Before the launch time the MET counts down as `T-`; at launch it reads `T-000:00:00:00` and then continues as `T+`.
You can also resize the MET on the fly: press **+** or **-**, or turn the mouse wheel over the window (hold **Ctrl**
for finer 1-point steps).

### Monitor a server with ping

1. In **Host / IPv4**, type the IPv4 address or host name to check.
2. Choose the **Interval (sec)** between checks (1 to 86400).
3. Pick the **Online bg** and **Offline bg** colors (green and red are good choices).
4. Tick **Enable ping**.

The status line shows the result and a countdown to the next check. Press **Ping now** (or **P**) to check immediately.

| Status shown | Meaning |
|--------------|---------|
| `checking...` | A ping is in progress. |
| `ON-LINE (12 ms)` | The host answered; the number is the round-trip time. |
| `OFF-LINE` | No answer was received within 3 seconds. |
| `OFF-LINE (host not found)` | The host name could not be looked up. |
| `INVALID HOST` | The text is not a valid IPv4 address or host name, or is `0.0.0.0`. |

**Keep in mind:** *off-line only means "no reply was received."* Some computers and firewalls deliberately ignore
ping, so a machine that is running can still show as off-line. Choose a target you know answers pings.

### Hiding the panel for a clean display

Choose **View ▸ Settings...** or press **O** to hide or show the settings panel. With it hidden, only the clock (and
MET) and the status line remain. The choice is remembered when you save your settings.

### Full-screen mode

Press **F11** (or choose **View ▸ Full Screen**) to fill the whole monitor with the display. The title bar, menu
and panel disappear. Press **F11** or **Esc** to come back. Turn on **Auto-fit to window** so the text fills the screen as well.

To always start full-screen, tick **Start in full screen** in the **Clock** group and save your settings. The keys
still work in full screen (except **O**), and the ping monitor keeps running.

### Put it on a second monitor

Drag the window to the other monitor and press **F11**. If you later unplug that monitor, the window will not
be lost: at the next start it is moved to the center of the nearest monitor (this can be turned off under
**File ▸ Center Window if Off-screen at Start-up**).

## 5. Keyboard and mouse shortcuts

| Key | Action |
|-----|--------|
| **O** | Hide or show the settings panel |
| **F11** | Full-screen mode on or off |
| **Esc** | Leave full-screen mode |
| **M** | Show or hide the MET |
| <b>:</b> or <b>;</b> | Show or hide seconds |
| **G** | Switch between GMT and local time |
| **+** / **-** | Make the MET bigger / smaller by 5 points |
| **Mouse wheel** | Same as **+** / **-** (with **Ctrl**: 1 point) |
| **P** | Ping now |
| **S** / **L** | Save / load settings |
| **H**, **?** or **F1** | Show the list of shortcuts |

The shortcuts work whenever the window has the keyboard focus. They are ignored while you are typing in a text box,
list or the launch date field, so typing a host name is never affected. If a shortcut seems dead, click on the
clock first and try again. **F1** works everywhere.

## 6. The menus

| Menu item | What it does |
|-----------|--------------|
| **File ▸ Save Settings** / **Load Settings** | Write or re-read your settings file. |
| **File ▸ Save Settings on Exit** | Save automatically whenever you close the window. |
| **File ▸ Center Window if Off-screen at Start-up** | Rescue a window that would start off the screen. |
| **File ▸ Exit** | Close the program. |
| **View ▸ Settings...** | Hide or show the settings panel. |
| **View ▸ Show MET**, **Show Seconds**, **24-Hour Time**, **Local Time instead of GMT**, **Auto-fit to Window** | The same as the matching settings. |
| **View ▸ Full Screen** | Full-screen mode on or off. |
| **Help ▸ Keyboard Shortcuts** | The list of shortcuts. |
| **Help ▸ User's Guide** | Opens this guide in your web browser. On Windows the file `users-guide.html` must be next to the program (or in a `doc` folder beside it). |
| **Help ▸ About** | The program icon, version, author and license. |

A tick next to an item means it is on.

## 7. Command line

You can start the program in a known state from a shortcut or script. Some useful examples:

```
PCDServerStatus --panel off --auto-fit --ping on --address 10.0.0.5
PCDServerStatus --fullscreen --local-time
PCDServerStatus --config mission1.ini
PCDServerStatus --launch "2027-03-14 09:30:00" --met-size 60 --save-only
```

`--help` lists every option. The complete list is in the main page (README), section *Command-line options*.
Options given on the command line override the saved settings for that run; add `--save` to keep them.

## 8. Saving your settings

Press **S** (or click **Save settings**) to store your choices. They are loaded automatically the next time the
program starts, including the window position and size. Tick **File ▸ Save Settings on Exit** to do this
automatically.

| System | Settings file |
|--------|---------------|
| Windows | `PCDServerStatus.ini`, in the same folder as the program |
| Linux | `~/.config/PCDServerStatus/PCDServerStatus.ini` |

The file is plain text and can be copied to another PC or given to a colleague. To start with a fresh set of
defaults, delete it (or start with `--defaults`). To use several setups, keep several files and start the program
with `--config FILE`.

## 9. Troubleshooting

| Problem | What to try |
|---------|-------------|
| The host always shows **OFF-LINE**, but the machine is up | The host may block ping. Try another address, or one you know answers (for example `8.8.8.8`). |
| **OFF-LINE (host not found)** | Check the spelling of the name and your network's DNS. Try the IP address instead. |
| **INVALID HOST** | Use letters, digits, hyphens and dots only. International names must be entered in `xn--` form. |
| A shortcut key does nothing | Click on the clock to move the keyboard focus out of a text box, then try again. |
| The settings panel has disappeared | Press **O** or choose **View ▸ Settings...**. In full-screen mode press **F11** first. |
| The window opened off the screen | It should move to the center of a monitor by itself. If not, check **File ▸ Center Window if Off-screen at Start-up**. |
| The time is a few seconds different from another clock | Use **GMT adj (s)** to match it. |
| The MET shows `T-` instead of `T+` | The launch time is still in the future, or was entered in local time by mistake. It is always **GMT**. |
| Linux: ping always fails | Install the `iputils-ping` package. |
| Linux: "cannot open the display" | Start the program from a terminal inside your desktop session, as the logged-in user (not through `sudo` or `ssh`). |
| Linux with Wayland: the window does not return to its saved position | Wayland does not let programs position their own windows. This is expected. |

## 10. Where to go next

- The main page (README) has the full reference, including every setting and the design of the program.
- The keyboard shortcuts are also built in: press **F1**.
