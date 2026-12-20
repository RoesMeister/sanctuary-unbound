# Sanctuary Unbound — unofficial Diablo II port for Linux Desktop

Back up `save/` before updating. Keep the existing launcher filename for updater compatibility.

**Experimental.** The desktop executable has been built and the updater's package handling has been tested with a local fixture. Display modes, controllers, sound, recording, installation through the updater, and LAN co-op still need testing on a Linux desktop.

Download the Linux x86-64 .tar.gz from [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases/latest). Extract this archive on an x86-64 Linux desktop with glibc 2.31 or newer and SDL2 2.26 or newer. Install SDL2 through your distribution's package manager. On Debian 12, the package is `libsdl2-2.0-0`. Install `ffmpeg` separately if you want to record gameplay.

Open the included `INSTALL.md` or follow the [online guide](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md) to export game data from your own copy of Diablo II: Resurrected. Place the resulting `data/` folder or optional `data.zip` beside the launcher. Loose files take precedence, so optional files and converted cinematics can still go in `data/`.

Open a terminal in the extracted folder. Keep the original launcher name, including the spaces.

```sh
./"Sanctuary Unbound.sh"
```
Add `--windowed` to launch it in a window. In Steam, add the launcher as a non-Steam game and run it without a forced Proton compatibility tool.

For optional [cutscenes](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md#optional-cinematics) and [recordings](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md#optional-gameplay-recording), use the folder containing the launcher as your port folder.

The launcher uses `save/` beside the game for characters and settings. For LAN co-op, use the same release version on Linux, Windows and handhelds.

## Updates

**Experimental.** Back up the entire `save/` folder before accepting an update. Package handling was tested with a local fixture. A complete update on a Linux desktop still needs verification.

The launcher checks GitHub Releases in the background. Install Python 3 and Tkinter to see update prompts. On Debian 12 these are the `python3` and `python3-tk` packages. The game still starts offline and can be launched without those packages.

The updater asks before downloading. If you accept, save and exit the game once the download is ready. The updater replaces the Linux launcher and program files. The updater is designed to preserve saves, settings, recordings and exported game data. Check your characters and stash after restarting.

Test builds are off by default. Run `./Sanctuary\ Unbound.sh --update-settings` to change this. To update manually, close the game and merge the contents of the new archive’s top-level folder into your current installation. Keep your existing `save/`, `recordings/`, `data/` and `data.zip`.

Please include the Linux distribution and version, desktop session (Wayland or X11), controller, and steps to reproduce when [reporting an issue](https://github.com/RoesMeister/sanctuary-unbound/issues). For LAN issues, also include the versions and platforms of the other devices.
