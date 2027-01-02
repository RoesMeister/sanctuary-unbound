# Sanctuary Unbound — Diablo II split-screen co-op

Play **Diablo 2** together on one screen or over your local network. Sanctuary Unbound is an unofficial, controller-friendly port based on [d2port](https://github.com/rodrireddev/d2r-re-imagination). It requires files from your own copy of **Diablo II: Resurrected** or **Diablo II with Lord of Destruction**.

**Current release · v0.604** — [Downloads and setup](#which-version-should-i-download) · [Roadmap](ROADMAP.md#next-release)

[Download v0.604](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) · [Installation guide](docs/install/INSTALL.md) · [LAN setup](#lan-cross-play) · [FAQ](#faq)

**Development preview** · [Watch the Warlock run and compare all eight classes](#warlock-graphics-generator-preview)

## Diablo II couch co-op on PC and handhelds

Stay together to share the screen. Walk apart or open your inventory and the view splits so the others can keep playing. Compact screens support two local players. On supported widescreen setups, you can try **four-player split-screen** (experimental).

[![Four players share one view, split into two pairs, then three and four views before regrouping](docs/screenshots/diablo-2-split-screen.gif)](docs/screenshots/README.md#four-player-local-co-op)

*Four players in the demo · 1 → 2 → 3 → 4 → 3 → 2 → 1 views. [View each layout at full size](docs/screenshots/README.md#four-player-local-co-op).*

**LAN cross-play for up to eight players.** We tested Windows, a PortMaster handheld, SteamOS and Android together. [See the devices and set up a LAN game](#lan-cross-play).

## Which version should I download?

**Game files required.** For Resurrected, use your own PC copy of Diablo II: Resurrected from either [Battle.net](https://us.shop.battle.net/en-us/product/diablo_ii_resurrected) or [Steam](https://store.steampowered.com/app/2536520/). Both work. A community tester confirmed the Steam files on a Powkiddy X55 running ROCKNIX with LibMali. [How to export your game files](docs/install/INSTALL.md#2-open-your-copy-of-resurrected)

**Prefer the original game?** Use your own Diablo II + Lord of Destruction installation. Download the same game package below and the [Classic tools for Windows](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-v0.604-Classic-Tools.zip). [Follow the Classic guide](docs/install/CLASSIC.md).

Choose **one** package for your device. If you're updating, **back up your entire `save/` folder first**.

| Platform | Download v0.604 |
| --- | --- |
| Windows x64 | [Sanctuary-Unbound-v0.604-Windows.zip](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-v0.604-Windows.zip) |
| Linux Desktop x86-64 (experimental) | [Sanctuary-Unbound-v0.604-Linux-x86_64.tar.gz](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-v0.604-Linux-x86_64.tar.gz) |
| PortMaster ARM64 | [sanctuaryunbound.zip](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/sanctuaryunbound.zip) |
| Raspberry Pi ARM64 (experimental) | [Sanctuary-Unbound-v0.604-Raspberry-Pi-ARM64.zip](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-v0.604-Raspberry-Pi-ARM64.zip) · [Pi OS and Batocera setup](docs/install/INSTALL.md#raspberry-pi-arm64-experimental) |
| Android ARM64 (experimental) | [Android 8+ APK](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-Android-ARM64-experimental-27.apk) · [Setup](docs/install/INSTALL.md#android-arm64-experimental) · [Touch controls](docs/install/INSTALL.md#android-touch-controls-experimental) |

![Sanctuary Unbound](assets/branding-v0600/GitHub.png)

[Download the latest beta](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) · [Installation guide](docs/install/INSTALL.md) · [Release notes for v0.604](https://github.com/RoesMeister/sanctuary-unbound/releases/tag/v0.604) · [Roadmap](ROADMAP.md) · [Steam community](https://steamcommunity.com/groups/sanctuaryunbound)

## Highlights in v0.604

- **Join a running LAN game or reconnect** after a disconnect. Travel to different acts independently. Guests keep their loot and XP while their own campaign stays intact.
- **Bring in more local players** during co-op on supported widescreens. Choose dynamic or always-split views independently on each device.
- **Play Classic or Resurrected** with one build. Classic brings back the original seven-character selection screen.
- **Explore new town exits** and wider paths in the Blood Moor, with smoother lighting, weather, shadows and day/night sound.
- **Earn character titles** for completing Baal's quest and use direct touch controls for skills and attributes on Android.

[![Watch the v0.604 gameplay trailer on YouTube. Four-player split-screen and eight-player LAN crossplay.](docs/artwork/coop-v0604.jpg)](https://youtu.be/L6eMRwlrR5c)
See [four local players split up and regroup](https://youtu.be/L6eMRwlrR5c?t=29) or jump to the [eight-player LAN demo](https://youtu.be/L6eMRwlrR5c?t=50). We recorded the LAN demo using three instances of the game on one PC.


[All changes in v0.604](docs/release-v0604.md) · [Controls and gameplay settings](docs/install/INSTALL.md#first-launch-and-controls)

### More features

| Spot valuable drops | Check a character’s progress |
| --- | --- |
| [![Beams over a rare item, a set ring, a unique shield and a rune](docs/screenshots/loot-beams.png)](docs/screenshots/README.md#loot-beams) | [![Lifetime statistics showing kills, time and distance](docs/screenshots/lifetime-statistics.png)](docs/screenshots/README.md#character-records) |
| Open **Loot Filter** to choose which drops get a beam. Turn on extra sound alerts independently. | Highlight a single-player save and choose **Stats** to see lifetime records and death history without loading the game. |

- **Hardcore** asks for confirmation before you start. Death is permanent. Select a fallen hero to view their [memorial](docs/screenshots/README.md#hardcore-memorial).
- **Potion belts** refill from your inventory. Each column has its own timer, so one spare potion only starts one refill.
- **[Xbox, Nintendo and PlayStation controllers](docs/install/INSTALL.md#default-face-buttons)** use consistent button positions across layouts. The right button confirms and the bottom button goes back. Choose dual-stick, single-stick or stickless controls.

### Explore and craft

[![Original automap showing the camp, river, waypoint and NPCs](docs/screenshots/automap.png)](docs/install/INSTALL.md#original-automap-graphics)

The full map and corner map use the original artwork. If you see simple outlines, [add the three automap files](docs/install/INSTALL.md#original-automap-graphics).

In single-player, open the **Horadric Cube Guide** from the Cube or the **Runeword Encyclopedia** from your stash. [Check ingredients and transfer items](docs/install/INSTALL.md#crafting-guides).

## Warlock Graphics Generator preview

What would the Warlock look like in classic Diablo II pixel art? Our experimental Windows generator turns the Warlock assets from your own **Diablo II: Resurrected** installation into DCC and COF files. These scenes come from a local test build.

| [Two angles · 16 loadouts](docs/warlock/warlock-run.gif) | [▶ Watch all 25 skills on YouTube · 3:20](https://youtu.be/5cFCrkM8Pec) |
| :---: | :---: |
| [<img src="docs/warlock/warlock-run-small.gif" width="460" alt="Warlock running forward and diagonally left, starting unarmed and cycling through 15 armor sets">](docs/warlock/warlock-run.gif) | [<img src="docs/warlock/showcase.jpg" width="460" alt="Watch the Sanctuary Unbound Warlock preview on YouTube">](https://youtu.be/5cFCrkM8Pec) |

**Can you spot the Warlock?** He's fourth from the left. All eight classes stand on the same patch of grass at the same scale, so you can compare their silhouettes, equipment and shadows.

[![The Warlock standing among the seven original Diablo II classes](docs/warlock/warlock-lineup.png)](docs/warlock/warlock-lineup.png)

[How the generator works and credits](docs/warlock/README.md) · [Weapon attacks at 0:55](https://youtu.be/5cFCrkM8Pec?t=55) · [Apocalypse at 3:04](https://youtu.be/5cFCrkM8Pec?t=184)

## Platforms

| Platform | Status | Setup |
| --- | --- | --- |
| Windows x86-64 | Beta | [Windows guide](docs/install/INSTALL.md#windows-pc) |
| PortMaster ARM64 handhelds | Beta, varies by device and firmware | [Handheld guide](docs/install/INSTALL.md#portmaster-handheld) |
| Linux Desktop x86-64 | Experimental | [Linux guide](docs/install/INSTALL-LINUX.md) |
| Raspberry Pi ARM64 | Experimental, hardware testing pending | [Pi OS Desktop and Batocera](docs/install/INSTALL.md#raspberry-pi-arm64-experimental) |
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
2. [Export Resurrected](docs/install/INSTALL.md#3-export-the-folders) or [prepare Classic](docs/install/CLASSIC.md) from your own game files on Windows.
3. [Install the port](docs/install/INSTALL.md#4-install-on-your-platform) and copy your exported folder or [create a single data.zip](docs/install/INSTALL.md#optional-single-file-game-data).

### Optional extras

- [Convert cutscenes with sound, step by step](docs/install/INSTALL.md#optional-cinematics). Use Command Prompt on Windows. The illustrated guide covers all seven filenames and shows where to copy the MPG files, even with `data.zip`.
- [Pack your game data](docs/install/INSTALL.md#optional-single-file-game-data). Use the PowerShell helper or pack manually if scripts are disabled.
- [Add localized voices](docs/install/INSTALL.md#optional-in-game-voices), [install Warlock icons](docs/install/INSTALL.md#optional-warlock-skill-icons-and-panels) or [record gameplay](docs/install/INSTALL.md#optional-gameplay-recording).

![Choose an existing character or the campfire card to create a new one](docs/screenshots/character-select.png)

## What you can do

- **Local co-op.** Play with up to two people on compact displays. Four-player local co-op is experimental on supported widescreen setups.
- **Dynamic split-screen.** Share a view when nearby. The screen splits as players move apart or open individual menus.
- **[LAN cross-play](#lan-cross-play).** Play with up to eight people across devices. Linux Desktop and Android support is experimental.
- **Join and reconnect.** Use the same release, data type (Classic or Resurrected) and character mode. The host must stay online. A new or returning device can join a running game with one eligible character if there is a free seat and the replay history still fits. Guests keep loot, XP and gold. Their solo act, quests, waypoints and difficulty unlocks stay separate.
- **[Keyboard controls](docs/install/INSTALL.md#keyboard-controls-experimental) are experimental.** Play solo or share one keyboard in local co-op. One player uses WASD and the other uses the arrow keys.
- **Set up your controller.** Remap buttons and assign primary and secondary skill sets. Adjust the HUD and display for your screen, with optional scanlines and CRT curvature.
- **Manage loot on a small screen.** Set loot filters per character, name your stash tabs and configure how the belt refills potions.
- **Capture gameplay.** Use the pause menu to take screenshots or record short gameplay clips on supported setups.
- **Create a character at the campfire.** Browse classes in an in-engine selection scene with animated sprites and an on-screen keyboard.

[See all four split-screen layouts in the same co-op session](docs/screenshots/README.md#four-player-local-co-op).

| Four players together | Four views with two inventories open |
| --- | --- |
| ![Four local players together in camp](docs/screenshots/four-player-shared.png) | ![Four independent views with inventories open](docs/screenshots/four-player-split.png) |

[See the controller layout, languages and more gameplay screenshots](docs/screenshots/README.md)

### LAN cross-play

<a href="docs/screenshots/lan-crossplay.jpg"><img align="right" width="310" src="docs/screenshots/lan-crossplay.jpg" alt="The Rogue Encampment on a Windows PC, a PortMaster handheld and a Legion Go running SteamOS"></a>

We tested four devices in one game. The photo shows Windows, a PortMaster handheld and a Lenovo Legion Go running SteamOS. An Android phone joined the same session and took the photo.

1. Connect every device to the same local network and run the same game version.
2. Host a LAN game on one device. Join from the others and choose characters in the lobby.
3. Start when ready. To join later or reconnect, select the running game. Allow time to catch up with the host.

**Legion Go on SteamOS:** In Steam, open the game's controller properties and select **Enable Steam Input**. The default setting gave us inconsistent controls. [Linux setup](docs/install/INSTALL-LINUX.md)

<br clear="right">

### Share your character

On **Choose Character**, highlight a single-player save and choose **Stats → Export PNG**. Find your card in `screenshots/profiles/`. Living heroes appear in their equipped gear. A fallen Hardcore hero's memorial shows the fatal hit.

| Softcore | Hardcore | Hardcore memorial |
| --- | --- | --- |

| [![Softcore profile](docs/screenshots/softcore-profile.png)](docs/screenshots/softcore-profile.png) | [![Living Hardcore hero](docs/screenshots/hardcore-profile.png)](docs/screenshots/hardcore-profile.png) | [![Hardcore memorial](docs/screenshots/fallen-hardcore.png)](docs/screenshots/fallen-hardcore.png) |

These examples use simulated records for the same test hero. [See what the cards include](docs/screenshots/README.md#shareable-character-cards) or [learn how to keep the death image when moving a save](docs/install/INSTALL.md#character-statistics-and-hardcore).

## FAQ

### Is this a Diablo 2 split-screen mod?

Sanctuary Unbound runs in its own engine. You launch it separately and supply the game files yourself. No Blizzard game data is included.

### Can I use the original Diablo II discs?

Yes, with Lord of Destruction. We recommend English 1.14b. [Prepare your Classic installation](docs/install/CLASSIC.md). Keep Classic and Resurrected in separate folders.

### Can two people play on one PC without controllers?

Yes. [Shared keyboard controls](docs/install/INSTALL.md#keyboard-controls-experimental) are experimental. One player moves with WASD and the other with the arrow keys.

### Can I join a LAN game after it starts?

Yes. Use the same release, data type (Classic or Resurrected) and character mode. The host must stay online. A new or returning device can join a running game with one eligible character if there is a free seat and the replay history still fits. Guests keep loot, XP and gold. Their solo act, quests, waypoints and difficulty unlocks stay separate.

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
