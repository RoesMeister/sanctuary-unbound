# Sanctuary Unbound v0.600

Sanctuary Unbound is the new name for Diablo II Reimagined, an unofficial Diablo II port for PC and handhelds. Bring your own Diablo II: Resurrected data. This beta is independent of Blizzard Entertainment. The PortMaster installation folder is now `ports/sanctuary_unbound/`.

## Before you update

Close the game. Back up the entire `save/` folder outside the installation, including the shared stash, settings and fallen characters. Keep this backup until you have checked your characters and stash.

**PortMaster handhelds**

1. Back up `ports/diablo-ii/save/` to your computer **before** uninstalling anything.
2. Extract `sanctuary_unbound.zip` into `ports/`. Copy the contents of the old save folder into `ports/sanctuary_unbound/save/`. Avoid a nested `save/save/`. If the destination already contains saves, back up both and choose one complete set. Matching slot names can overwrite characters.
3. Copy your `data.zip`, loose `data/` folder or both into `ports/sanctuary_unbound/`. Keep any recordings, screenshots and optional FFmpeg binary you want.
4. Launch **Sanctuary Unbound** and verify your characters and stash before removing the old port.

**Windows and Linux** — Update in the existing game folder. Keep `save/` and your game data in place. The older desktop filenames are intentional for updater and shortcut compatibility.

**The repository name stays the same for v0.601.** [Release notes for v0.601](https://github.com/RoesMeister/sanctuary-unbound/releases/tag/v0.601).

[Installation and migration guide](https://github.com/RoesMeister/sanctuary-unbound/blob/v0.600/docs/install/INSTALL.md) · [Steam community](https://steamcommunity.com/groups/sanctuaryunbound)

## Downloads

| Platform | File |
| --- | --- |
| PortMaster ARM64 | `sanctuary_unbound.zip` |
| Windows x64 | `Reimagined-Port-v0.600-Windows.zip` |
| Linux Desktop x86-64 (experimental) | `Reimagined-Port-v0.600-Linux-x86_64.tar.gz` |

Choose your platform archive under **Assets**. GitHub’s source archives are for developers. File checksums are in `SHA256SUMS.txt`.

## What's new

- Hardcore in solo, local co-op and LAN, with a record of fallen characters.
- Experimental PvP and ear trophies.
- Optional uncompressed `data.zip` for easier copying. Loose files still work and take precedence.
- Run button Hold or Toggle, compact performance display and improved potion-slot selection.
- Windows x64, PortMaster ARM64, and experimental Linux Desktop x86-64 builds.

Start LAN with all devices in the lobby and on the same release. Joining or reconnecting from a separate device after the game starts is planned for a follow-up.

## Desktop upgrades

Keep your existing installation folder. Windows and Linux continue to use `save/` in that folder. The first regular Windows launch with existing saves copies the files into `save-backup-v0.600/` once. Make an independent backup before updating. Keep the existing desktop filenames for compatibility with shortcuts and the previous updater. Download the full archive for new artwork and illustrated instructions.

## Also in this build

- Start + Select fallback and earlier startup logging on handhelds.
- Updated potion refill allocation, shop price display and game-session reset for the Cow Level portal.
- New DII artwork, Steam library images and Windows icon.
- Use v0.600 on every device for LAN play.
