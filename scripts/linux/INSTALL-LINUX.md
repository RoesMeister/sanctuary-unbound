# Sanctuary Unbound — unofficial Diablo II port for Linux Desktop

Back up `save/` before updating. Keep the existing launcher filename for updater compatibility.

**Experimental.** The built-in controls on the Lenovo Legion Go were tested in SteamOS Gaming Mode with Steam Input explicitly enabled. The Legion Go also passed a LAN co-op test with Windows, Android and PortMaster connected at the same time. Other Linux setups, recording and automatic updates still need testing.

## Legion Go controller setup

1. Close the game. If you used `Add to Steam.sh`, reopen Steam.
2. In your Steam Library, open **Sanctuary Unbound → Properties → Controller**.
3. Set the override for this game to **Enable Steam Input**. Leave global settings unchanged.
4. Launch the game. With the default Xbox layout, B confirms, A goes back, Select pauses and R1 opens the map.

If A tries to add a second player, Select opens the map or the stick moves a mouse pointer, check this setting first. **Use default settings** gave partial control in testing. Choose **Enable Steam Input** even if you normally use the default setting.

## Installation

Download the Linux x86-64 .tar.gz from [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases/latest). Extract this archive on an x86-64 Linux desktop with glibc 2.31 or newer and SDL2 2.26 or newer. Install SDL2 through your distribution's package manager. On Debian 12, the package is `libsdl2-2.0-0`. Install `ffmpeg` separately if you want to record gameplay.

Follow [INSTALL.md](INSTALL.md) to export game data from your own copy of Diablo II: Resurrected. Place the resulting `data/` folder or optional `data.zip` beside the launcher. Loose files take precedence, so optional files and converted cinematics can still go in `data/`.

Open a terminal in the extracted folder. Keep the original launcher name, including the spaces.

```sh
./"Sanctuary Unbound.sh"
```
Add `--windowed` to launch it in a window. To install the shortcut and artwork, fully exit Steam in Desktop Mode and run `Add to Steam.sh` from the extracted game folder. Reopen Steam and follow the controller steps above. Alternatively, add the launcher as a non-Steam game and run it without a forced Proton compatibility tool.

For optional [cutscenes](INSTALL.md#optional-cinematics) and [recordings](INSTALL.md#optional-gameplay-recording), use the folder containing the launcher as your port folder.

The launcher uses `save/` beside the game for characters and settings. For LAN co-op, use the same release version on Linux, Windows and handhelds.

## Updates

**Experimental.** Back up the entire `save/` folder before accepting an update. Package handling was tested with a local fixture. A complete update on a Linux desktop still needs verification.

The launcher checks GitHub Releases in the background. Install Python 3 and Tkinter to see update prompts. On Debian 12 these are the `python3` and `python3-tk` packages. The game still starts offline and can be launched without those packages.

The updater asks before downloading. If you accept, save and exit the game once the download is ready. The updater replaces the Linux launcher and program files. The updater is designed to preserve saves, settings, recordings and exported game data. Check your characters and stash after restarting.

Test builds are off by default. Run `./Sanctuary\ Unbound.sh --update-settings` to change this. To update manually, close the game and merge the contents of the new archive’s top-level folder into your current installation. Keep your existing `save/`, `recordings/`, `data/` and `data.zip`.

Please include the Linux distribution and version, desktop session (Wayland or X11), controller, and steps to reproduce when [reporting an issue](https://github.com/RoesMeister/sanctuary-unbound/issues). For LAN issues, also include the versions and platforms of the other devices.
