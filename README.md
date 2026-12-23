# Sanctuary Unbound

## Which version should I download?

> **Installing for the first time or updating manually?** On Windows and Linux, choose the file starting with **Sanctuary-Unbound**. Skip both `Reimagined-Port` files. They contain the same game and are only there for older automatic updaters.

Choose **one** package for your device. If you're updating, **back up your entire `save/` folder first**.

| Platform | Download v0.603 |
| --- | --- |
| Windows x64 | [Sanctuary-Unbound-v0.603-Windows.zip](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/Sanctuary-Unbound-v0.603-Windows.zip) |
| Linux Desktop x86-64 (experimental) | [Sanctuary-Unbound-v0.603-Linux-x86_64.tar.gz](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/Sanctuary-Unbound-v0.603-Linux-x86_64.tar.gz) |
| PortMaster ARM64 | [sanctuaryunbound.zip](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/sanctuaryunbound.zip) |
| Android ARM64 (experimental) | [Android 8+ APK](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/Sanctuary-Unbound-Android-ARM64-experimental-10.apk) · [Setup](docs/install/INSTALL.md#android-arm64-experimental) · [Touch controls](docs/install/INSTALL.md#android-touch-controls-experimental) |

![Sanctuary Unbound](assets/branding-v0600/GitHub.png)

**Sanctuary Unbound** (formerly Diablo II Reimagined) is an unofficial Diablo II port designed for controllers. Play solo, share a screen with friends or connect PCs and handhelds over your local network. The port is based on [d2port](https://github.com/rodrireddev/d2r-re-imagination) and requires game data from your own copy of **Diablo II: Resurrected**.

[Download the latest beta](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) · [Installation guide](docs/install/INSTALL.md) · [Release notes for v0.603](https://github.com/RoesMeister/sanctuary-unbound/releases/tag/v0.603) · [Roadmap](ROADMAP.md) · [Steam community](https://steamcommunity.com/groups/sanctuaryunbound)

**LAN cross-play tested on four devices in one session** — Windows, PortMaster, Android and a Lenovo Legion Go running SteamOS. Use v0.603 on every device and connect before starting. On the Legion Go, explicitly select **Enable Steam Input** in the game's Steam controller properties.

## Highlights in v0.603

- **Android preview** with the [first experimental touch layout](docs/install/INSTALL.md#android-touch-controls-experimental) and physical controller support.
- **Original automap graphics** on the full and corner maps. [Add missing files without rebuilding your desktop or PortMaster ZIP](docs/install/INSTALL.md#original-automap-graphics).
- **Smoother split-screen transitions**, widescreen HUD improvements, three video scaling modes and a fix for a LAN desync when players move apart.
- **Singleplayer crafting guides** in the Horadric Cube and stash. Check ingredients and move them into place before crafting.
- **Shareable character profiles and Hardcore memorials**, equipment inspection, expanded statistics, improved summons and gameplay assist balancing.

[All changes in v0.603](docs/release-v0603.md) · [Controls and gameplay settings](docs/install/INSTALL.md#first-launch-and-controls)

### More features

| Spot valuable drops | Check a character’s progress |
| --- | --- |
| [![Beams over a rare item, a set ring, a unique shield and a rune](docs/screenshots/loot-beams.png)](docs/screenshots/README.md#loot-beams) | [![Lifetime statistics showing kills, time and distance](docs/screenshots/lifetime-statistics.png)](docs/screenshots/README.md#character-records) |
| Open **Loot Filter** to choose which drops get a beam. Turn on extra sound alerts independently. | Highlight a single-player save and choose **Stats** to see lifetime records and death history without loading the game. |

- **Hardcore** asks for confirmation before you start. Death is permanent. Select a fallen hero to view their [memorial](docs/screenshots/README.md#hardcore-memorial).
- **Potion belts** refill from your inventory. Each column has its own timer, so one spare potion only starts one refill.
- **[Xbox, Nintendo and PlayStation controllers](docs/install/INSTALL.md#default-face-buttons)** use consistent button positions across layouts. The right button confirms and the bottom button goes back. Choose dual-stick, single-stick or stickless controls.

[Previous release notes](docs/release-v0602.md#changes-since-v0601)

## Platforms

| Platform | Status | Setup |
| --- | --- | --- |
| Windows x86-64 | Beta | [Windows guide](docs/install/INSTALL.md#windows-pc) |
| PortMaster ARM64 handhelds | Beta, varies by device and firmware | [Handheld guide](docs/install/INSTALL.md#portmaster-handheld) |
| Linux Desktop x86-64 | Experimental | [Linux guide](docs/install/INSTALL-LINUX.md) |
| Android ARM64 | Experimental | [Android guide](docs/install/INSTALL.md#android-arm64-experimental) |

Linux Desktop and Android remain experimental. Feedback on other devices, controllers and updates is welcome.

### PortMaster handhelds

- [Download the latest PortMaster version for ARM64 handhelds (sanctuaryunbound.zip)](https://github.com/RoesMeister/sanctuary-unbound/releases/latest/download/sanctuaryunbound.zip)
- [View release notes and all downloads](https://github.com/RoesMeister/sanctuary-unbound/releases/latest)

Install `sanctuaryunbound.zip` in `ports/`. The game uses `ports/sanctuaryunbound/`.

**Launcher update.** Before updating, back up your `save/` folder and the old `Sanctuary Unbound.sh` outside the ports folder. Start `Diablo II - Sanctuary Unbound.sh` and check your characters and stash. Once everything works, manually delete only the old `Sanctuary Unbound.sh` from the launcher folder (`ports/` or `ROMS/Ports/` on muOS). Refresh the games list if both entries appear. Keep the new launcher, game folders, saves and data. Automatic save import leaves the old launcher untouched.

**Upgrading from an older folder?** Back up your saves and leave the old folder on the card. The launcher can import saves on first launch. Copy your game data separately. [Follow the migration steps](docs/install/INSTALL.md#handheld-save-migration) before starting the game.

## First installation

1. [Download the archive for your platform](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) under **Assets**.
2. [Export the game folders](docs/install/INSTALL.md#3-export-the-folders) from your own copy of Diablo II: Resurrected on a Windows PC.
3. [Install the port](docs/install/INSTALL.md#4-install-on-your-platform) and copy your exported folder or [create a single data.zip](docs/install/INSTALL.md#optional-single-file-game-data).

### Optional extras

- [Convert cutscenes with sound, step by step](docs/install/INSTALL.md#optional-cinematics). Use Command Prompt on Windows. The illustrated guide covers all seven filenames and shows where to copy the MPG files, even with `data.zip`.
- [Pack your game data](docs/install/INSTALL.md#optional-single-file-game-data). Use the PowerShell helper or pack manually if scripts are disabled.
- [Add localized voices](docs/install/INSTALL.md#optional-in-game-voices), [install Warlock icons](docs/install/INSTALL.md#optional-warlock-skill-icons-and-panels) or [record gameplay](docs/install/INSTALL.md#optional-gameplay-recording).

![Choose an existing character or the campfire card to create a new one](docs/screenshots/character-select.png)

## What you can do

- **Local co-op.** Play with up to two people on compact displays. Four-player local co-op is experimental on supported widescreen setups.
- **Dynamic split-screen.** Share a view when nearby. The screen splits as players move apart or open individual menus.
- **LAN cross-play.** Up to eight players can play together across Windows PCs and PortMaster handhelds. Use the same release on every device. Linux Desktop LAN is experimental.
- **Join in the lobby.** All devices must connect before the game starts. A device cannot join or reconnect to a running session. Reconnecting a local controller is a separate action.
- **[Keyboard controls](docs/install/INSTALL.md#keyboard-controls-experimental) are experimental.** Play solo or share one keyboard in local co-op. One player uses WASD and the other uses the arrow keys.
- **Set up your controller.** Remap buttons and assign primary and secondary skill sets. Adjust the HUD and display for your screen, with optional scanlines and CRT curvature.
- **Manage loot on a small screen.** Set loot filters per character, name your stash tabs and configure how the belt refills potions.
- **Capture gameplay.** Use the pause menu to take screenshots or record short gameplay clips on supported setups.
- **Create a character at the campfire.** Browse classes in an in-engine selection scene with animated sprites and an on-screen keyboard.

| Shared screen | Split screen |
| --- | --- |
| ![Four local players together in camp](docs/screenshots/four-player-shared.png) | ![Four independent views with inventories open](docs/screenshots/four-player-split.png) |

[See the controller layout, languages and more gameplay screenshots](docs/screenshots/README.md)

### Share your character — preview

The next update lets you export a PNG from **Stats**. A living hero appears in their equipped gear. A fallen Hardcore hero's memorial shows the moment they died. Both include lifetime records, gear and defeated bosses.

<a href="docs/screenshots/README.md#shareable-character-cards"><img src="docs/screenshots/softcore-profile.png" width="360" alt="Softcore character profile with equipped gear and lifetime records"></a>

[Compare the Softcore, Hardcore and memorial examples](docs/screenshots/README.md#shareable-character-cards). These previews use simulated statistics from a test build.

## Updates and community

- [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases) lists downloads, changes and known issues by version. See also the [v0.600 renaming notes](docs/release-v0600.md) and [detailed changelog](scripts/handheld-package/CHANGELOG-AFTER-V0.302.md).
- [Share screenshots, clips and controller layouts on Steam](https://steamcommunity.com/groups/sanctuaryunbound).
- [Report an issue](https://github.com/RoesMeister/sanctuary-unbound/issues) with your build version, device and steps to reproduce it.
- [Volunteer pixel art](docs/warlock-art.md) to contribute a new 2D Warlock sprite.

The port builds contain the engine and support files. Keep your imported game data and saves in your own installation.

## Credits and license

Sanctuary Unbound builds on [d2port](https://github.com/rodrireddev/d2r-re-imagination) by **rodrireddev** and its contributors. The engine is distributed under the [MIT license](LICENSE). Diablo II and Diablo II: Resurrected are Blizzard Entertainment titles. Sanctuary Unbound is a fan project.

Thanks to The Phrozen Keep and the [D2MOO team](https://github.com/ThePhrozenKeep/D2MOO). The engine generates sequence tables from D2MOO's SequenceTbls.cpp and follows its reconstruction for map generation, monster AI, spawning, quests and items. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for details.

The [original d2port documentation](UPSTREAM.md) covers the upstream release, including Raspberry Pi, Batocera and browser setup.
