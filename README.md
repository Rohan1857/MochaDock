# MochaDock

A Mac-style dock, a notch, glass windows and a night-sky theme for Windows 11. No background app: a small program adds the look at sign-in and then exits.

![The notch at the top and the dock at the bottom](pictures/desktop.png)

## Install

1. Click **Code > Download ZIP** at the top of this page, then unpack the ZIP.
2. Double-click **Install.cmd**. If Windows shows a blue "protected your PC" window, click **More info > Run anyway** (the files are not signed).
3. Click **Yes** when Windows asks for permission. That is for starting the dock at sign-in and for the folder icon.
4. Restart the PC once.

Or paste this into PowerShell:

```powershell
irm https://raw.githubusercontent.com/Rohan1857/MochaDock/main/install.ps1 | iex
```

Only the dock and glass, without the colours, icons, sounds, clock screen and classic right-click menu: `.\install.ps1 -NoTheme`

**Remove it:** press `Win+R`, enter `%LOCALAPPDATA%\MochaDock`, double-click **Uninstall.cmd**, then restart the PC. Your old colours, icons, sounds, screen saver and right-click menu come back.

### Read this first

- **Tested on one PC only**: Windows 11 build 26300, with "Automatically hide the taskbar" turned on. On other versions some parts may not show up, and a Windows update can break it.
- It works by loading its own files into Explorer, the Start menu and the notification panels. Antivirus programs may complain about that, and a fault could make Explorer restart.
- Do not use it together with other taskbar changers such as Windhawk mods, ExplorerPatcher or StartAllBack.
- Some comments and test programs in the source are written for the author's PC.

## What it changes

### Notch
At the top middle of the screen, with light in the song's colours flowing around it while music plays. It shows the cover, song, heart, buttons, battery and time.

**Click it** to open the song bar (drag the dot to move in the song), four buttons (Wi-Fi, Bluetooth, night light, flight mode) and the brightness and volume sliders.

![While a song plays: closed and open](pictures/notch-song.png)

Without music it gets shorter: date, time and battery.

![Without a song: closed and open](pictures/notch-no-song.png)

- It hides while a window is under it, so it does not cover browser tabs. Rest the mouse on the top edge of the screen for a moment and it comes back.
- It steps aside while you drag something to the top, because Windows shows its own share bar there.
- It takes no shortcuts and never takes the keyboard away from the window you type in.
- Point at the bottom right corner to see Windows' own icons there.
- Works with any player that shows up in Windows' media controls. The heart only works with the player Aeri (turn on Aeri > Settings > Connections > Stream Deck).
- The brightness slider is for the built-in screen of a laptop. **Not tested yet:** switching Wi-Fi, Bluetooth and flight mode with the buttons.

**Rather have music and the clock at the bottom?** Press `Win+R`, enter `%LOCALAPPDATA%\MochaDock`, make an empty file named `notch off.txt` there and restart the PC. You then get a music player on the left, with a card that opens when you click the song, and a clock in the right corner. The language and bell icons are hidden there: `Win+Space` still changes the language and `Win+N` still opens notifications.

![With the notch off: music player and card](pictures/music-card.png)
![With the notch off: the dock and the corner with the clock](pictures/bottom-corner.png)

### Dock and waiting light
The same light flows around the dock while music plays, with a soft light under the app that plays.

![The dock with the flowing glow](pictures/dock-glow.png)

When an app wants your attention, a soft light and a small dot show on its icon until you open it, in place of Windows' red square.

![Two apps are waiting](pictures/waiting-light.png)

It also works for command-line tools in Windows Terminal, after you turn on their bell by hand:

| Where | Setting |
|---|---|
| Windows Terminal, `settings.json` | `"profiles": { "defaults": { "bellStyle": ["audible", "taskbar"] } }` |
| Claude Code, `~/.claude/settings.json` | `"preferredNotifChannel": "terminal_bell"` |
| Codex, `~/.codex/config.toml` | under `[tui]`: `notifications = true` and `notification_method = "bel"` |
| agy | its `notifications` setting |

### Window previews
Point at an app in the dock: its windows show as a small list on glass, with picture, name, state and close button. The light flows around the edge while music plays.

![Window previews as a list](pictures/window-previews.png)

### Clock screen
After 5 minutes away, a glass card shows the time and the song that is playing, with the light around the whole screen. It is a normal Windows screen saver: change the time or turn it off under **Settings > Personalization > Lock screen > Screen saver**.

![Clock screen](pictures/clock-screen.png)

### Start menu
A greeting, the pinned apps and every app in one grid, on glass with the same light.

![Start menu](pictures/start-menu.png)

### File Explorer
![File Explorer as glass](pictures/file-explorer.png)

### Right-click menu
![Glass right-click menu](pictures/right-click-menu.png)

### Run, Properties and copying
![Run](pictures/run.png)
![Copy window](pictures/copy.png)
![Properties](pictures/properties.png)

### Quick settings
Notifications and calendar, volume popup, Alt+Tab and taskbar menus get the same glass.

![Quick settings](pictures/quick-settings.png)

### Everything search
If [Everything](https://www.voidtools.com/) is installed, it gets dark colours and glass. Its old settings are kept in `theme\Everything settings before.ini`.

![Everything](pictures/everything.png)

### Icons
Folders, drives and your own folders. The This PC and Recycle Bin icons are included but not switched on.

![Icons](pictures/icons.png)

### Sounds
A soft piano set for 19 Windows events, in [`app/theme/sounds`](app/theme/sounds).

### Windows Terminal (by hand)
Copy `terminal/terminal-glass-blue.png` to a folder `Wallpapers` in your user folder. In Terminal open **Settings > Open JSON file** and merge in [`terminal/theme.json`](terminal/theme.json). It needs the [Catppuccin Mocha](https://github.com/catppuccin/windows-terminal) colour scheme and the JetBrainsMono Nerd Font.

![Terminal](pictures/terminal.png)

### New wallpaper at every sign-in (by hand)
[`wallpaper/NewWallpaper.cpp`](wallpaper/NewWallpaper.cpp) picks a random wallpaper and lock screen picture from a folder, then exits. Bring your own pictures.

*All pictures use made-up content. The notch, dock, corner, previews, clock, music, menu, Run, Properties and copy pictures come from the test programs in `src`; the first picture puts the notch and the dock together on one backdrop; the others are the real windows. In the Start menu picture a name and one app were removed.*

## Build it yourself

Needs Visual Studio 2022 Build Tools (C++) and the Windows 11 SDK. If they are installed somewhere else, change the path at the top of `src\build_v2.cmd`.

```powershell
cd src
.\get_winui_headers.ps1        # once: headers from Microsoft's NuGet packages
foreach ($p in 'loader','dock','start','glass','peek','clock','card','files','menu') { cmd /c .\build_v2.cmd $p }
```

The results land in `build`. `MochaDock2.exe` is the launcher; rename it to `MochaDock.exe`.

| File | What it is |
|---|---|
| `loader_v2.cpp` | the launcher |
| `dock_v2.cpp`, `glow.h`, `like.h` | dock, music player, glow, heart |
| `notch.h`, `ctl.h` | the notch, its buttons and sliders |
| `card.cpp` | the music card, its own program |
| `glass.cpp`, `glass_look.h` | glass for panels, and all look values |
| `files.cpp`, `filesglass.cpp` | File Explorer |
| `menu.cpp`, `old.cpp`, `menuglass.cpp` | right-click menu, small old windows, Everything |
| `peek.cpp` | window previews |
| `clock.cpp` | clock screen |
| `start.cpp`, `tone.h` | Start menu |
| `barhost.cpp`, `notchhost.cpp`, `peekhost.cpp` | pretend taskbar, notch and previews, for testing without touching the real ones |

## Thanks

- [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu, included in `src/minhook` under its own licence
- [TranslucentTB](https://github.com/TranslucentTB/TranslucentTB) and the [Windhawk](https://windhawk.net/) mods, whose public source showed how Windows' taskbar, File Explorer and menus can be reached
- [Catppuccin](https://catppuccin.com/) for the colours it started from
