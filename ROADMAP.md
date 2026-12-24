# Roadmap

These priorities and ideas may change. See [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases) for shipped changes and [Platforms](README.md#platforms) for current support.

## Release order

Version 0.603 introduced an experimental Android build. A four-device LAN session passed on Windows, Linux (SteamOS), Android and PortMaster.

1. **Improve LAN play across devices.** Support joining, leaving and reconnecting during a session, including split-screen guests on connected devices. Allow up to eight simultaneous players, reuse free slots for different characters and keep the session running while at least one player remains on the host device. Test the world progression options below.
2. **Expand Android support.** Test on more devices, improve save portability and refine the optional touch controls.

### Android control goals

- Refine movement, skill switching and the Menu and Inventory controls for different aspect ratios.
- Test the existing potion orbs and level-up shortcuts on more screen sizes. Extend direct touch selection to more tabs and keep directional navigation available.
- Let players adjust touch control size, placement and opacity. Check that the overlay returns reliably after disconnecting a controller.

## Current testing priorities

- **Four-player local co-op.** Test controller assignment and local controller reconnection, split-screen transitions, menus and performance on widescreen devices.
- **LAN cross-play.** Test longer sessions, additional handhelds and save persistence across all four platforms.
- **Hardcore characters.** Solo, local co-op and LAN have distinct character pools and permanent death. Local Hardcore has a separate shared stash. Verify the fallen-character picker and mixed-mode rejection on real devices.
- **PvP and ear trophies.** The pause menu supports town-only hostility declarations. Melee and many missile and area attacks can hit hostile players, and PvP deaths drop a persistent ear trophy. Verify each skill and gear effect against the original and playtest local and LAN duels, including Hardcore deaths.
- **Original 2D Warlock artwork.** Start with a single pose or short walk cycle and test its readability on a handheld. See the [volunteer artist call](docs/warlock-art.md).

- **Rogue Encampment exits.** Support original camp layouts with exits in different directions. Update Blood Moor placement, transitions, zone boundaries and pathfinding for each layout. Verify that both areas remain connected across many seeds and new games.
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

### Research — higher-resolution sprites

First check whether players can extract higher-resolution 2D sprites directly from their own game files. If suitable sprites are unavailable, we’ll drop this idea. The Warlock is the only character we’re considering for original sprite work.

Any higher-resolution sprites would be optional and would affect rendering only. Classic and higher-resolution clients must be able to play together over LAN with identical animation timing, collisions and combat. Handhelds with 1 GB of RAM should never need to download or load the extra artwork.

## LAN and local co-op world progression

Before starting a game, the host would choose how the party shares a world.

- **Host Progression** continues the campaign of the host device’s starting Player 1. Save world progress to that character while they play.
- **New World** starts everyone in Act I. Save this world separately so the group can resume it later without overwriting anyone’s campaign.

Guests join at the party’s current point in the story. They keep loot, gold, XP, levels, skills and lifetime statistics. Their own quests, waypoints and Act unlocks stay unchanged. Track permanent quest rewards per character to prevent duplicate bonuses.

If the starting player leaves, the next local player on the host device takes over session controls. The party keeps its current world and quest progress. Taking over never replaces the world or writes it into the successor’s campaign.

## Ideas to explore

- **Classic + LoD and Resurrected in the same LAN session.** The experimental OG D2 build imports English Classic 1.14b and Lord of Destruction MPQs into `data.zip`. Separate same-data tests passed on one PC. In a mixed test, the two clients connected but disagreed on unit health and random state before anyone moved. The first sync check failed at tick 25 with either host. Keep the two editions separate until both simulate the same world. Verify movement, combat, loot, quests and saves with both host choices on real devices, including a handheld.
- **Classic data import.** Test the full campaign, NPC dialogue, cinematics and additional languages. Investigate reading MPQs directly. The standard release still requires Resurrected data.
- **More platforms.** Investigate a macOS build and test packaging, controller support and performance.
- **Borrow or transfer a character over LAN.** In the character picker, browse characters offered by another device on the local network. The owner gets a **Borrow / Transfer / Decline** prompt. **Borrow** lets a guest play their character on the host's TV, including split-screen, while their handheld can be off. When the session ends, the host keeps the temporary save and prompts the guest to reopen the game on their device. Sync XP, inventory and personal stash back, keeping the guest’s own campaign intact, then remove the temporary character from the host's list once the handoff is confirmed. Keep the original save on the owner's device until sync succeeds. **Transfer** permanently moves the character to the receiving player profile after the destination confirms it saved the character. The host can also use this flow while setting up a solo session. Shared stash contents stay with the host's game.
- **Sync your own character across devices.** Pick up where you left off when moving between your PC and handheld. Explore local-network sync with a clear choice if both devices have played the character since the last sync.
- **Offline device-to-device play.** Explore whether a direct wired connection can support LAN play on handhelds without a Wi-Fi network.

## Suggestions welcome

[Open an issue](https://github.com/RoesMeister/sanctuary-unbound/issues/new) with a short title starting with **Suggestion**. Describe what you’d like to do, which device or platform you use, and what would make the feature useful to you. Screenshots or examples are welcome. Ideas here are open for discussion and have no scheduled release.
