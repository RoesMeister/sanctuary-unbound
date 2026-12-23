## Sanctuary Unbound v0.603

**Installing for the first time or updating manually?** On Windows and Linux, choose the file starting with **Sanctuary-Unbound**. Skip both `Reimagined-Port` files. They contain the same game and are only there for older automatic updaters.

- **Windows** — [`Sanctuary-Unbound-v0.603-Windows.zip`](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/Sanctuary-Unbound-v0.603-Windows.zip)
- **Linux / SteamOS** — [`Sanctuary-Unbound-v0.603-Linux-x86_64.tar.gz`](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/Sanctuary-Unbound-v0.603-Linux-x86_64.tar.gz)
- **PortMaster** — [`sanctuaryunbound.zip`](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/sanctuaryunbound.zip)
- **Android** — [`Sanctuary-Unbound-Android-ARM64-experimental-10.apk`](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.603/Sanctuary-Unbound-Android-ARM64-experimental-10.apk)

[Installation guide](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md) · [Android step by step](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md#android-arm64-experimental) · [Touch controls diagram](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md#android-touch-controls-experimental)

**Before updating**, back up your entire `save/` folder, including your shared stash. Keep your existing game data and use the same version on every device for LAN play.

### Original automap graphics

The full map and corner map now use the original graphics from your own Diablo II: Resurrected export. Rivers, bridges, paths and walls are easier to distinguish. The map leaves the world visible underneath, with clearer labels for waypoints, explored exits, NPCs and players.

**Still seeing simple outlines?** Older exports may be missing map files. On PortMaster, Windows and Linux Desktop, close the game and copy these three files from your export into a `data/` folder beside `data.zip`. Create the subfolders as needed.

- `data/global/excel/automap.txt`
- `data/global/ui/automap/maximap.dc6`
- `data/global/ui/automap/maximaps.dc6`

On PortMaster, both `data/` and `data.zip` go in `ports/sanctuaryunbound/`. Loose files take priority, so there's no need to rebuild the ZIP. On Android, include the files in the ZIP before importing it. If the detailed map already appears, you're all set.

[Step-by-step instructions and folder layout](https://github.com/RoesMeister/sanctuary-unbound/blob/v0.603/docs/install/INSTALL.md#original-automap-graphics)

### Android preview · ARM64

This is the first experimental touch layout. Feedback on button placement and size is welcome.

- Import your own uncompressed `data.zip` (Store mode, with `data/` at the top level). Android keeps the imported copy in private app storage. Install updates over the existing app. Uninstalling can erase your saves.
- Play in landscape with touch controls or a controller. Connecting a controller hides the touch overlay.
- Touch controls cover movement, both skill sets, potions via the life and mana globes, loot selection, weapon swapping, walking and running, the map, inventory and menus.
- Use directional controls in menus, tap characters in the LAN lobby and tap the red + buttons to spend attribute or skill points.
- Includes an adaptive app icon and an optional update check. Downloads require confirmation and Android handles installation.

### Co-op and LAN

**Tested together in one LAN session** — Windows, Linux Desktop (Legion Go running SteamOS), Android and PortMaster. Players moved apart, opened menus independently, changed areas and continued playing after a player left.

- Fixed a cause of LAN desyncs when players moved apart on different screen sizes. Monster activation no longer depends on screen width.
- Added automated tests for walking apart in the Blood Moor and for four-player camera transitions. Joining a running LAN game from a new device remains a known limitation.
- Cameras split later, ease into position and merge when players are closer. Each pair can split independently. Menus open immediately, with a short delay after closing to avoid repeated splits.
- Level-up sounds now play only on the device where the character levelled up.

### Video and interface

- Choose **Pixel Perfect** (Windows and Linux default), **Sharp** (PortMaster and Android default) or **Smooth**. Full-screen Pixel Perfect supports split-screen and CRT effects at 720p, 1080p, 1440p and 4K.
- Widescreen HUDs place skills side by side where space allows. Narrow views stack them. Improved three-player sizing, stamina icon spacing and level-up buttons. The + buttons appear only while points remain.
- Shorter, colour-coded player labels, red backgrounds on unidentified items and a subtler battery indicator you can disable under **Map and Interface**.
- Smoother roof and wall fades, revised lighting and occasional rain in early Act I outdoor areas.

### Summons and effects

- Ravens circle and dive at enemies. Druid spirits animate more consistently.
- Wolves, bears, skeletons and other ground followers react at different times, wander while idle, adjust their pace and crowd each other less around turns and doorways.
- Dire Wolves can consume available corpses for a 20-second damage bonus.
- Improved the visibility and positioning of Paladin auras, Barbarian shouts and Druid effects.

### Crafting guides · Singleplayer

- Open the **Horadric Cube Guide** from the Cube. Review ingredients and confirm transfers. In town you can use your stash and move unrelated contents to storage. Outside town only the Cube and inventory are available. You still press Transmute yourself.
- Open the **Runeword Encyclopedia** from the stash. Check the non-magical base, socket count, rune order and bonuses. Transfer runes to your inventory and insert them manually in the listed order.
- Green borders mark individual ingredients you own and complete recipes. Use LB/RB for tabs, up/down for recipes and left/right for ingredient details.

### Character profiles and Hardcore memorials

- Track total kills including minions, champions, unique monsters, named elites and act bosses. Individual names appear after the first kill.
- Expanded lifetime records cover playtime, distance, damage dealt, critical hits, life lost, mana spent, closest call, biggest hits dealt and survived, unique items found, rune count and highest rune, mercenary deaths, PvP kills and ears collected. New counters start tracking after the update.
- Inspect equipped items and their properties on living characters and fallen Hardcore characters. Memorials have a larger death image and scrollable pages for death details, records, gear and kills.
- From character selection, choose **Stats → Export PNG** to save a shareable profile or memorial in `screenshots/profiles/`.

### Hardcore and gameplay assists

Hardcore disables God Mode and Unlimited Mana. Other assists have separate Hardcore settings. Enabling one triggers a warning and permanently records its use in participating Hardcore characters' statistics and memorials.

| Active setting | Gameplay effect |
| --- | --- |
| God Mode | No XP or regular loot. Quest items still drop. |
| Unlimited Mana | 50% less XP and 50% less damage from mana-based attacks. |
| Unlimited Stamina | Personal run-speed bonuses are disabled. Global speed settings still apply. |
| Item durability loss disabled | 25% less gold. |
| No Identification | 10% less gold, or 35% less with durability loss disabled. |
| Scroll Stacking | No gameplay penalty. |

### Controls and installation

- Singleplayer remembers the last character and pauses automatically if the controller disconnects. The main menu shows the game version.
- Corrected Nintendo button positions and prompts. Improved Steam controller and keyboard navigation, including character naming. Optional joystick calibration is available in `save/controller-positions.txt`.
- Linux Desktop includes `Add to Steam.sh` to add or update the shortcut and artwork.
- **Legion Go on SteamOS** — Before launching, open the game's **Properties → Controller** in Steam and explicitly select **Enable Steam Input**. The default setting gave partial control in testing. Disabling Steam Input made the game difficult to exit.
- Updated translations and expanded the installation guide with illustrated steps for PowerShell, packed data, optional cinematics and audio, PlayStation buttons and experimental two-player keyboard controls.
