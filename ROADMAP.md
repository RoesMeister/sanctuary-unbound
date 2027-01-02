# Roadmap

These priorities and ideas may change. See [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases) for shipped changes and [Platforms](README.md#platforms) for current support.

## Next release

These changes are under review for a future build. They may change before release.

- **LAN on handhelds.** A test session between an RG353M and an Android phone ran smoothly for much of the session, but the phone later dropped out. We’re checking disconnects, reconnects and what guests keep after an interruption. The cause of the disconnect is still unknown.
- **Controller calibration.** A tester on a Powkiddy X55 confirmed that the four face buttons worked after calibration and stayed mapped after restarting the game. We still need to check other handhelds and firmware versions.
- **Combat feedback.** Local test builds can show optional damage numbers above enemies. We’re checking readability when one attack hits several targets on a small screen.

Broader Classic compatibility and Android control improvements remain on the [testing checklist](#current-testing-priorities).

## Shipped in v0.604

[Release notes](docs/release-v0604.md) · [Downloads](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) · [Classic setup](docs/install/CLASSIC.md)

[![Watch the v0.604 gameplay trailer on YouTube. Four-player split-screen and eight-player LAN crossplay.](docs/artwork/coop-v0604.jpg)](https://youtu.be/L6eMRwlrR5c)

**[Watch the v0.604 gameplay trailer on YouTube](https://youtu.be/L6eMRwlrR5c)** · 2:08

See [four local players split up and regroup](https://youtu.be/L6eMRwlrR5c?t=29) or jump to the [eight-player LAN demo](https://youtu.be/L6eMRwlrR5c?t=50). We recorded the LAN demo using three instances of the game on one PC.

### Joining a running game

Friends can join a running game and return after a disconnect.

| Situation | v0.603 | v0.604 |
| --- | --- | --- |
| A friend switches on another device after the game starts | Everyone has to return to the lobby. | Join the running game with an eligible saved character if a seat is free. |
| A guest loses connection | The disconnected device cannot rejoin that session. | Reconnect to the same host and catch up with the party, even if the local players have changed. |
| Two people start local co-op on a widescreen device | The starting party limits how many can play. | Bring in a third and fourth player during play. |
| A player leaves | A new device cannot take the vacant seat mid-game. | Reuse a free seat with another eligible character, up to eight players across devices. |

**How it works.** The host keeps a history of player inputs and party changes. A joining device replays them, then checks that its game state matches the host before taking a seat. The longer the session, the more there may be to catch up on.

**Current limits.** Join with one character per incoming device. Use the same build, game data type and character mode, and a character that has unlocked the difficulty. The host must stay online. If the host reaches the 32 MiB history limit, the session continues but new connections and reconnects are disabled for the rest of that game.

An automated test on one PC disconnected a guest, changed the host’s local party and successfully reconnected the guest. We also tested local co-op growing from two players to four. Repeating these tests across physical devices and longer sessions is still on the checklist.

### Optional fixed split-screen

Dynamic split-screen stays on by default. The first active local player on each device can turn on **Always Split** under **Settings → Map and Interface** when two or more people share that device. The setting is saved separately on each device. For example, two players on a guest PC can keep separate views while two players on the host PC still share a view whenever they’re close together.

### Character titles

The game shows a title before your character’s name based on the highest difficulty where you completed Baal’s quest. Existing saves with that quest recorded also qualify.

| Difficulty completed | Standard | Hardcore |
| --- | --- | --- |
| Normal | Slayer | Destroyer |
| Nightmare | Champion | Conqueror |
| Hell | Matriarch or Patriarch | Guardian |

### Classic and Resurrected in one build

Choose the download for your platform. The game detects the files you supply and shows **Classic** or **Resurrected** beside the version number on the main menu. Keep the two exports in separate installations.

The Classic preparation tool creates `data.zip` from your own installation of **Diablo II and Lord of Destruction (LoD)**. You do not need Resurrected for this setup. We tested and recommend the **English 1.14b** PC installation. Other patches, languages and modified installations are unverified.

**Language support.** Choose **Language** on the main menu to change the port's menus without rebuilding `data.zip`. The importer currently looks for English text tables and English movie files. Changing the menu language leaves the imported game text, voices and movies unchanged.

- **Seven classes and the original campfire screen.** Each hero steps forward when selected. The clip below shows all seven in Classic.
- **Classic content limits.** Classic excludes the Warlock, Terror Zones, other modes introduced in Resurrected, and any runes, runewords or items exclusive to Resurrected. The original expansion’s runes and runewords remain available.
- **Separate characters and shared stashes.** Classic uses `save/classic-lod/`. Resurrected keeps using `save/`. Back up the entire `save/` folder before updating.
- **Same-edition LAN only.** Classic can play with Classic and Resurrected with Resurrected across supported devices. [Mixed-edition LAN](#mixed-edition-lan-cross-play) is a separate research project.

![Classic character creation. The Amazon, Assassin, Necromancer, Barbarian, Paladin, Sorceress and Druid step forward in turn.](docs/screenshots/classic-selection.gif)

### Android skill and attribute controls

The virtual gamepad disappears while you spend points. Tap a skill to read its description, then tap **+ Learn** to spend one point. Tap an attribute to see its details or use the red **+** beside it to add a point. Connecting a controller restores the controller layout.

[Android setup and touch controls](docs/install/INSTALL.md#android-touch-controls-experimental)

### Light, weather and sound

- **Light sources.** Campfires and torches pulse at different rates. Light pools overlap more smoothly, with fewer hard edges and less visible banding. Projectiles use their own light colours and flicker settings, so a fireball casts a warm glow while ice spells cast blue light.
- **Day and night.** Outdoor brightness changes gradually through a 12-minute cycle. Area lighting and available daytime and nighttime sounds help distinguish locations.
- **Weather.** Rain builds and fades, storms darken the landscape and thunder follows lightning. Snow drifts in suitable Act V areas. Roof coverage reduces precipitation indoors.
- **Shadows and buildings.** Animated character silhouettes follow movement and equipment. Roofs and walls fade more selectively as you walk behind them, especially around larger buildings in Harrogath.
- **Local graphics settings.** Choose Performance, Classic or Enhanced for lighting, shadows and weather. Players can use different profiles in the same LAN session. The Classic graphics profile is independent of which game files you use.

### A different way out of camp

The map seed selects one of four Rogue Encampment layouts. Lut Gholein also has two possible exits, north and west. Different seeds can put the exit on different sides of town. Starting another character does not guarantee a different exit.

Blood Moor now connects to the selected gate. Where the river crosses the boundary, it continues into the wilderness with a bridge to the other bank. Trees and terrain fill the exposed corners beside the camp. Low walls and rock formations are spaced farther apart to leave wider paths. Fewer Fallen camps and smaller groups give zombies and Quill Rats more room in the opening area.

## Release order

Version 0.603 introduced an experimental Android build. A four-device LAN session passed on Windows, Linux (SteamOS), Android and PortMaster.

1. **Improve LAN play across devices.** Test longer games, mixed local parties, session continuity after a disconnect and world progression options.
2. **Expand Android support.** Test on more devices, improve save portability and refine the optional touch controls.

### Android control goals

- Refine movement, skill switching and the Menu and Inventory controls for different aspect ratios.
- Test the existing potion orbs and level-up shortcuts on more screen sizes. Extend direct touch selection to more tabs and keep directional navigation available.
- Let players adjust touch control size, placement and opacity. Check that the overlay returns reliably after disconnecting a controller.

## Current testing priorities

- **Four-player local co-op.** Test controller assignment and local controller reconnection, split-screen transitions, menus and performance on widescreen devices.
- **LAN cross-play.** Repeat the [mid-game join and reconnect tests](#joining-a-running-game) across physical devices. Check longer sessions and save persistence.
- **Hardcore characters.** Solo, local co-op and LAN have distinct character pools and permanent death. Local Hardcore has a separate shared stash. Verify the fallen-character picker and mixed-mode rejection on real devices.
- **PvP and ear trophies.** The pause menu supports town-only hostility declarations. Melee and many missile and area attacks can hit hostile players, and PvP deaths drop a persistent ear trophy. Verify each skill and gear effect against the original and playtest local and LAN duels, including Hardcore deaths.
- **Original 2D Warlock artwork.** Start with a single pose or short walk cycle and test its readability on a handheld. See the [volunteer artist call](docs/warlock-art.md).

- **Rogue Encampment exits.** All four layouts passed initial route checks with both data sets. Keep testing the bridges, forest edges and routes to the Den of Evil and Cold Plains across more seeds.
- **New-game world seeds.** Investigate seed selection when starting another game from the menu, including appropriate map persistence for single-player characters and synchronized LAN games.
- **Desktop updates.** Check that existing Windows installations find new releases. Test the full update on Linux desktops. Verify save preservation on both platforms.

## Quality of Life & Accessibility

We want to keep these features optional so you can choose what helps you and keep the classic experience. Smooth play on handhelds with 1 GB of RAM remains a priority. These ideas have no release date yet.

### Maintainer’s favorites

- **Death Recap.** Show which enemies hit you and how much damage you took by type in the last few seconds before death.
- **Loot beams (available in v0.602).** Test visibility and performance on compact displays.
- **Loot sounds (available in v0.602).** Test the optional alerts alongside the existing rune and jewel sounds on handheld speakers.
- **[Runeword Encyclopedia and Horadric Cube Guide](docs/install/INSTALL.md#crafting-guides) (available in v0.603).** Test ingredient detection and item transfers with full inventories.
- **Advanced character statistics (first version in v0.602).** Show totals for bonuses such as Magic Find, life steal and cast speed, with breakpoints where we can verify them.

### More ideas

- **Advanced item information.** Show item level and possible stat ranges alongside actual rolls. Highlight suitable bases for runewords.
- **Controller-friendly stash filters.** Cycle through item categories and dim unrelated items without moving anything.
- **Built-in loot filter presets.** Offer starting profiles for beginners, leveling, endgame and stricter filtering.
- **Web-based loot filter editor.** Build a filter in a browser and export it for use on a PC or handheld.
- **Companion positioning (improved in v0.603).** Test mixed groups in narrow passages and check that movement stays synchronized across LAN players.

### Optional GPU upscaling for Windows and Linux

We’re considering a prototype for v0.605, using [Project Diablo 2’s D2GL fork](https://github.com/Project-Diablo-2/d2gl) as a reference. The goal is to make the existing sprites look sharper on large displays without requiring new artwork.

- Start with one shader in our own renderer, then compare up to three options against Pixel Perfect, Sharp and Smooth. Keep all existing modes available.
- Compare the same scenes at 1080p and 4K in single-player and every split-screen layout for two to four players. Check motion, text and HUD readability, frame rate and memory use.
- Keep graphics settings local so players can mix rendering modes over LAN. Leave the existing PortMaster renderer unchanged for 1 GB handhelds.

### Research — higher-resolution sprites

First check whether players can extract higher-resolution 2D sprites directly from their own game files. If suitable sprites are unavailable, we’ll drop this idea. The Warlock is the only character we’re considering for original sprite work.

Any higher-resolution sprites would be optional and would affect rendering only. Classic and higher-resolution clients must be able to play together over LAN with identical animation timing, collisions and combat. Handhelds with 1 GB of RAM should never need to download or load the extra artwork.

## LAN and local co-op world progression

The host campaign leads in v0.604. Guests keep character gains while retaining their own campaign. A future option could let the host choose between these worlds before starting.

- **Host Progression** continues the campaign of the host device’s starting Player 1. Save world progress to that character while they play.
- **New World** starts everyone in Act I. Save this world separately so the group can resume it later without overwriting anyone’s campaign.

Guests join at the party’s current point in the story. They keep loot, gold, XP, levels, skills and lifetime statistics. Their own quests, waypoints and Act unlocks stay unchanged. Track permanent quest rewards per character to prevent duplicate bonuses.

If the starting player leaves, the next local player on the host device takes over session controls. The party keeps its current world and quest progress. Taking over never replaces the world or writes it into the successor’s campaign.

### Headless dedicated server for LAN play

Explore running a private game on a NAS or Raspberry Pi without a display or a host player. Friends could connect over the local network or through their own VPN.

- Let an authorized player start or resume a saved world through a small local web interface.
- Keep the shared world on the server between sessions. Players bring their own characters and keep their personal campaign progress separate.
- Test reconnects, safe saving after a disconnect, and CPU and memory use on low-power hardware, starting with a Raspberry Pi.

This is a research idea with no target release. The current headless mode runs automated tests only.

### Public online games

If private hosting works well, explore running a few always-on public servers where players can join a game without arranging a host or setting up a VPN. Before opening a public test, evaluate server security, moderation, character saves and hosting costs. No public servers are scheduled yet.

### LAN over USB-C without Wi-Fi

Test whether two handhelds can play together over a single USB-C data cable using their OTG ports. One handheld would act as the USB host and the other as a USB network adapter. Check which devices and firmware support those roles, then test lobby discovery, gameplay and reconnecting after unplugging the cable. Publish the working combinations and setup steps if the tests succeed.

## One build for Classic and Resurrected

**Current status.** v0.604 detects Classic or Resurrected data. [Prepare Classic files](docs/install/CLASSIC.md). Mixed-edition LAN remains under investigation.

- **One download per platform.** Verify automatic detection of Classic or Resurrected data on every platform, whether packed in `data.zip` or supplied as loose files. Explain what to fix if files are missing or the two editions are mixed in one folder.
- **Match features to the files available.** Use each player’s own graphics, audio and translations. Offer the seven original expansion classes with Classic + LoD data. Keep Warlock, Terror Zones and other edition-specific features available only where supported.
- **Protect characters and stashes.** Check compatibility before loading or joining. Explain which characters or items are incompatible and leave the original saves untouched.
- **Expand Classic testing.** Verify all five acts, NPC dialogue, cinematics and additional languages on PC and handhelds. Explore reading MPQ archives directly as an alternative to conversion.

### Mixed-edition LAN cross-play

**Experimental, not yet playable.** With the current LAN design, each device runs the simulation independently. Classic and Resurrected use different game tables, so the first mixed test failed its synchronization check at tick 25.

A prototype lets the host run the simulation while the guest sends movement input. Two processes on one PC matched all 800 snapshots in each direction, with each edition taking a turn as host. The host reached the Blood Moor. The guest received player and monster data without rendering a playable view.

1. **Build the guest view.** Draw the host’s world using local assets. Keep controls responsive and smooth out movement between updates.
2. **Agree on shared content in the lobby.** Limit mixed sessions to compatible classes, gear and modes. Keep game files on each player’s device.
3. **Synchronize gameplay.** Let the host resolve combat, summons, loot and quests. Test saving, joining mid-game and reconnecting, including local split-screen guests.
4. **Verify on real devices.** Test both host choices across PC and handhelds. Check bandwidth, memory use and performance on 1 GB devices before enabling mixed play in the regular menu.

## Companion Mode (single-player first)

A future idea for after the LAN improvements. In a single-player game, you could hire one of your other saved characters to fight alongside you.

- **Recruit in town.** Every NPC who hires out mercenaries would offer a separate **Hire Companion** dialogue option. Browse your saved characters by name, class and level, just like the mercenary list.
- **Choose how they fight.** Set a companion to Aggressive, Defensive, Support, Ranged or Passive. Choose their active skills and let the AI handle movement and combat.
- **Manage their build.** Companions earn XP and level up. You decide how to spend their attribute and skill points and what gear they wear. Their own quest progress stays exactly where they left it.
- **Share the load.** Each companion keeps their own inventory. Transfer loot between characters or bring a companion along as a pack mule. Item transfers need to be safe across saves, with no lost or duplicated gear.
- **Scale the challenge.** Increase difficulty with party size, as in multiplayer.

The first version would be single-player only. Party limits and Hardcore death rules are still open for discussion.

## Ideas to explore

- **More platforms.** Investigate a macOS build and test packaging, controller support and performance.
- **Borrow or transfer a character over LAN.** In the character picker, browse characters offered by another device on the local network. The owner gets a **Borrow / Transfer / Decline** prompt. **Borrow** lets a guest play their character on the host's TV, including split-screen, while their handheld can be off. When the session ends, the host keeps the temporary save and prompts the guest to reopen the game on their device. Sync XP, inventory and personal stash back, keeping the guest’s own campaign intact, then remove the temporary character from the host's list once the handoff is confirmed. Keep the original save on the owner's device until sync succeeds. **Transfer** permanently moves the character to the receiving player profile after the destination confirms it saved the character. The host can also use this flow while setting up a solo session. Shared stash contents stay with the host's game.
- **Sync your own character across devices.** Pick up where you left off when moving between your PC and handheld. Explore local-network sync with a clear choice if both devices have played the character since the last sync.
- **Offline device-to-device play.** Explore whether a direct wired connection can support LAN play on handhelds without a Wi-Fi network.

## Suggestions welcome

[Open an issue](https://github.com/RoesMeister/sanctuary-unbound/issues/new) with a short title starting with **Suggestion**. Describe what you’d like to do, which device or platform you use, and what would make the feature useful to you. Screenshots or examples are welcome. Ideas here are open for discussion and have no scheduled release.
