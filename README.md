<div align="center">

<img src="assets/nid.png" alt="Nid icon" width="128" />

# Nid

**Every window in its place.**

A small native utility for Windows: choose which screen your windows go to, tile them in one click, and never lose a window on a screen you can't see again.

![Version](https://img.shields.io/badge/version-1.2.0-648cff)
![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D4)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C)
![License](https://img.shields.io/badge/license-MIT-38a169)

<br />

[![Download Nid for Windows](https://img.shields.io/badge/Download-Nid%201.2.0%20for%20Windows-2D68DC?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/Masafir/Nid/releases/download/v1.2.0/Nid-1.2.0-Setup.exe)

<sub>Installer, 2.3 MB · [Portable version (zip)](https://github.com/Masafir/Nid/releases/download/v1.2.0/Nid-1.2.0-x64.zip) · [All versions](https://github.com/Masafir/Nid/releases)</sub>

<sub>The interface is in French for now.</sub>

</div>

---

## Why Nid?

Sharing a screen with another computer causes a well-known problem. Windows thinks the screen is still available while it is actually showing the other machine. Windows and dialog boxes therefore open there, where you can neither see them nor bring them back.

Nid solves this in two ways:

- **A screen can be “hidden”.** Anything that opens or lands on it comes straight back to the main screen, without stealing focus.
- **An interface shows your screens and your windows.** It always opens on the main screen, and you choose where each window goes in a few clicks.

The executable is about 460 KB: C++20, Win32, Direct2D and the Windows DWM thumbnails. It needs no .NET, Electron or browser runtime. In the background, Nid uses about 2 MB of private memory.

## Install

Download **`Nid-1.2.0-Setup.exe`** from the [Releases](https://github.com/Masafir/Nid/releases) page and run it. It installs into your Windows account, without administrator rights. It adds Nid to the Start menu and offers to start it when you sign in, in the notification area. Uninstall Nid from Settings > Apps.

Prefer a portable version? Get `Nid-1.2.0-x64.zip`, unzip it and run `Nid.exe`.

**Updates:** once a day, Nid asks GitHub for the number of the latest version. If there is a new one, a **“Mise à jour”** (update) button appears at the top of the window: one click downloads it, checks its SHA-256 and installs it. Nothing about you or your files is sent, and nothing is downloaded without a click. To turn the daily check off, untick **“Vérifier les mises à jour une fois par jour”** in the ⋯ menu.

## What you can do

- **See your screens drawn to scale**, with the position and icon of each window, and **live previews of all your windows**.
- **Send windows to a screen.** Click windows to select them, then click a screen; or drag a window straight onto a screen. Each screen has its own color, repeated on its windows, and your main screen is always number 1.
- **Choose the layout:**
  - **Mosaïque** (tiles): the screen is shared. Two windows make two halves, three make three columns, four make four squares; beyond that, Nid makes a grid. Windows are placed in the order you selected them.
  - **Plein écran** (full screen): each window is maximized on the chosen screen. Switch between them with `Alt+Tab`.
  - **Garder la taille** (keep size): the window is simply centered on the chosen screen.
- **Tidy a screen in one click**: the **Ranger** button next to each screen tiles all the windows on it.
- **Hide a screen** while another computer is using it. Its windows come back to the main screen, including maximized and minimized ones.
- **Bring everything back** to the main screen with one click or a shortcut.

## Shortcuts

These shortcuts work everywhere, even when Nid's interface is closed.

| Shortcut | Action |
| :--- | :--- |
| `Ctrl+Alt+N` | Open Nid (on the main screen) |
| `Ctrl+Alt+H` | Hide the secondary screens, or show them again |
| `Ctrl+Alt+R` | Bring all windows back to the main screen |

In the Nid window:

| Gesture | Action |
| :--- | :--- |
| Click a window | Select or deselect it |
| Drag a window onto a screen | Send it there, along with the whole selection if it was selected |
| Double-click | Show that window |
| Right-click | Menu: send to a screen, show, minimize |
| `Ctrl+A` | Select all |
| `Esc` | Clear the selection, then close the interface |

## Day to day

1. Run `Nid.exe`.
2. Closing the window does not quit Nid: it stays in the notification area. From its icon you can hide each screen, bring windows back and set Nid to start when you sign in.
3. When you switch the secondary screen to the other computer, press `Ctrl+Alt+H`. When you come back, press `Ctrl+Alt+H` again.

Hidden screens are remembered between starts. If a screen is unplugged, Nid ignores it while it is away; in every case, at least one screen stays visible.

## Build

Requirements: Visual Studio Build Tools 2022 or later with the C++ Desktop component, CMake and the Windows SDK.

```powershell
.\build.ps1
```

The executable is written to `dist\Nid.exe`, with the MSVC runtime linked statically (`/MT`). To produce the installer and the portable archive in `dist\`, run `.\packaging\build-release.ps1`, which needs [Inno Setup 6](https://jrsoftware.org/isinfo.php). Regenerate the icon with `python tools\make_icon.py` (requires Pillow). Settings are stored in `%APPDATA%\Nid\settings.ini`.

| To change | File |
| :--- | :--- |
| Screens, names and stable identifiers | `src/core/monitors.cpp` |
| Window list, moving, maximizing | `src/core/window_ops.cpp` |
| Tile layout | `src/core/layout.cpp` |
| Hidden screen protection | `src/core/guard.cpp` |
| Settings and start at sign-in | `src/core/settings.cpp` |
| Drawing and layout | `src/ui/render.cpp` |
| Messages, actions, global shortcuts | `src/ui/window.cpp` |
| Notification area and menu | `src/ui/tray.cpp` |

## Current limitations

- **Windows does not know that the screen is showing another computer**: hiding it is manual, with a shortcut. Automatic detection of the screen's active input (DDC/CI) is being considered, but it depends on the screen model.
- **Windows running as administrator**: Windows does not let a normal app move them. Nid marks them with a red shield. If needed, use **⋯ → Relancer en administrateur** (restart as administrator).
- **Minimum sizes**: some windows refuse to shrink below a given size and may spill out of their tile.
- **The mouse** can still move onto the hidden screen; only windows are kept off it.
- Nid has been tested on **a single machine**: Windows 11, a 4K screen at 150% and a 1080p screen at 100%.
- The executable is **not signed**: Windows SmartScreen may show a warning.

## License

MIT.
