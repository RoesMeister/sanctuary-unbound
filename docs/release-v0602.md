# Sanctuary Unbound v0.602

[Installation and save migration](https://github.com/RoesMeister/sanctuary-unbound/blob/v0.602/docs/install/INSTALL.md) · [Steam community](https://steamcommunity.com/groups/sanctuaryunbound) · [Discord testing thread](https://discord.com/channels/1122861252088172575/1578183581795094671)

**Back up your entire `save/` folder before updating.** You need your own Diablo II: Resurrected data. No commercial game files are included.

## Choose one download

- **PortMaster ARM64** — `sanctuaryunbound.zip`. Launch **Diablo II – Sanctuary Unbound**. The installation folder remains `ports/sanctuaryunbound/`. The Multiverse submission is under review.
- **Windows x64** — `Sanctuary-Unbound-v0.602-Windows.zip`. Start `Sanctuary Unbound.exe`.
- **Linux Desktop x86-64 (experimental)** — `Sanctuary-Unbound-v0.602-Linux-x86_64.tar.gz`. Run `Sanctuary Unbound.sh` natively.
- **Older desktop updaters** use the two `Reimagined-Port` packages automatically. These contain the same game builds with legacy filenames. You don't need both versions.

## Updating

On handheld, keep your current `save/`, `data/`, `data.zip` and videos. After checking your characters and stash with the new launcher, manually remove **only** the old `Sanctuary Unbound.sh` from the Ports list and refresh it. If migrating from `sanctuary_unbound/` or `diablo-ii/`, keep the old folder. First launch can import saves into an empty profile. Copy game data separately.

On desktop, automatic updates keep your existing shortcut target. For a manual update, extract into the existing game folder and point Steam at the new launcher. The repository has moved to [RoesMeister/sanctuary-unbound](https://github.com/RoesMeister/sanctuary-unbound).

## Changes since v0.601

- Character statistics, lifetime records, death history and Hardcore confirmation.
- Optional loot beams, belt refill changes and improved potion selection.
- Updated split-screen menus, companion portraits, summon spacing and map markers.
- Right face button confirms (Xbox B, Nintendo A). Bottom goes back, left swaps or sells and top cycles panels. Fixed a controller assignment issue when two identical controllers press the same button together.
- Fixed invisible character corpses after reloading. Updated destructible objects, drops and Fallen Shaman behavior.
- Battery status, mouse cursor improvements and separate LAN diagnostic logs.

**Known LAN issue** — Use v0.602 on all devices and join before starting. Moving far apart can cause a disconnect. If this happens, please share the matching `lan-host-*.log` and `lan-guest-*.log` from the game folders. External late join and reconnect remain unsupported. Four-player local co-op and PvP are experimental.
