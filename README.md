# MochaDock

A Mac-style dock, glass windows and a night-sky theme for Windows 11. No background app: a small program adds the look at sign-in and then exits.

![The dock with the flowing glow](pictures/dock-glow.png)

## Install

1. Click **Code > Download ZIP** at the top of this page, then unpack the ZIP.
2. Double-click **Install.cmd**. If Windows shows a blue "protected your PC" window, click **More info > Run anyway** (the files are not signed).
3. Click **Yes** when Windows asks for permission. That is for starting the dock at sign-in and for the folder icon.
4. Restart the PC once.

Or paste this into PowerShell:

```powershell
irm https://raw.githubusercontent.com/Rohan1857/MochaDock/main/install.ps1 | iex
```

Only the dock and glass, without the colours, icons, sounds and classic right-click menu: `.\install.ps1 -NoTheme`

**Remove it:** press `Win+R`, enter `%LOCALAPPDATA%\MochaDock`, double-click **Uninstall.cmd**, then restart the PC. Your old colours, icons, sounds and right-click menu come back.

### Read this first

- **Tested on one PC only**: Windows 11 build 26300, with "Automatically hide the taskbar" turned on. On other versions some parts may not show up, and a Windows update can break it.
- It works by loading its own files into Explorer, the Start menu and the notification panels. Antivirus programs may complain about that, and a fault could make Explorer restart.
- Do not use it together with other taskbar changers such as Windhawk mods, ExplorerPatcher or StartAllBack.
- Some comments and test programs in the source are written for the author's PC.

## What it changes

### Music: glow, player and card
Light in the song's colours flows around the dock, the player and the card while music plays, with a soft light under the app that plays. Works with any player that shows up in Windows' media controls. The heart only works with the player Aeri (turn on Aeri > Settings > Connections > Stream Deck).

![Music player and card](pictures/music-card.png)

### File Explorer
![File Explorer as glass](pictures/file-explorer.png)

### Right-click menu
![Glass right-click menu](pictures/right-click-menu.png)

### Run, Properties and copying
![Run](pictures/run.png)
![Copy window](pictures/copy.png)
![Properties](pictures/properties.png)

### Quick settings
The Start menu, notifications and calendar, volume popup, Alt+Tab and taskbar menus get the same glass.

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

*All pictures use made-up content. The dock, music, menu, Run, Properties and copy pictures come from the test programs in `src`; the others are the real windows.*

## Build it yourself

Needs Visual Studio 2022 Build Tools (C++) and the Windows 11 SDK. If they are installed somewhere else, change the path at the top of `src\build_v2.cmd`.

```powershell
cd src
.\get_winui_headers.ps1        # once: headers from Microsoft's NuGet packages
foreach ($p in 'loader','dock','start','glass','card','files','menu') { cmd /c .\build_v2.cmd $p }
```

The results land in `build`. `MochaDock2.exe` is the launcher; rename it to `MochaDock.exe`.

| File | What it is |
|---|---|
| `loader_v2.cpp` | the launcher |
| `dock_v2.cpp`, `glow.h`, `like.h` | dock, music player, glow, heart |
| `card.cpp` | the music card, its own program |
| `glass.cpp`, `glass_look.h` | glass for panels, and all look values |
| `files.cpp`, `filesglass.cpp` | File Explorer |
| `menu.cpp`, `old.cpp`, `menuglass.cpp` | right-click menu, small old windows, Everything |
| `start.cpp` | smaller Start menu |

## Thanks

- [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu, included in `src/minhook` under its own licence
- [TranslucentTB](https://github.com/TranslucentTB/TranslucentTB) and the [Windhawk](https://windhawk.net/) mods, whose public source showed how Windows' taskbar, File Explorer and menus can be reached
- [Catppuccin](https://catppuccin.com/) for the colours it started from
