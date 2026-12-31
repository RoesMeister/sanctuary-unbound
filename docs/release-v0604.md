# Sanctuary Unbound v0.604

[Watch the gameplay trailer](https://youtu.be/L6eMRwlrR5c) · [Installation guide](https://github.com/RoesMeister/sanctuary-unbound/blob/v0.604/docs/install/INSTALL.md) · [Classic setup](https://github.com/RoesMeister/sanctuary-unbound/blob/v0.604/docs/install/CLASSIC.md)

**Back up your complete save folder before updating.** Update all LAN devices together. Use the same game data type on every device. Classic and Resurrected cannot join each other.

## Highlights

- **Join a running LAN game or reconnect** after a disconnect. Travel to different acts independently. Guests keep their loot and XP while their own campaign stays intact.
- **Bring in more local players** during co-op on supported widescreens. Choose dynamic or always-split views independently on each device.
- **Play Classic or Resurrected** with one build. Classic brings back the original seven-character selection screen.
- **Explore new town exits** and wider paths in the Blood Moor, with smoother lighting, weather, shadows and day/night sound.
- **Earn character titles** for completing Baal's quest and use direct touch controls for skills and attributes on Android.

## Downloads

| Platform | File |
| --- | --- |
| Windows x64 | `Sanctuary-Unbound-v0.604-Windows.zip` |
| PortMaster ARM64 | `sanctuaryunbound.zip` |
| Linux x86-64 (experimental) | `Sanctuary-Unbound-v0.604-Linux-x86_64.tar.gz` |
| Raspberry Pi ARM64 (experimental) | `Sanctuary-Unbound-v0.604-Raspberry-Pi-ARM64.zip` |
| Android ARM64 (experimental) | `Sanctuary-Unbound-Android-ARM64-experimental-27.apk` |
| Optional Windows preparation tools for Classic | `Sanctuary-Unbound-v0.604-Classic-Tools.zip` |

Supply your own game files. For Classic, use Diablo II with Lord of Destruction. We recommend English 1.14b. For Resurrected, use your Battle.net or Steam installation.

## Updating

- **PC and Linux** — If your updater cannot find this release, extract the package manually in your game folder. Keep `save/`, `data/`, `data.zip` and recordings. Point your shortcut at `Sanctuary Unbound.exe` or `Sanctuary Unbound.sh`.
- **PortMaster** — Extract over the existing installation. Keep `ports/sanctuaryunbound/save/` and your game data. If two launchers appear, verify your characters first, then manually remove only the old `Sanctuary Unbound.sh`.
- **Android** — Install the APK over the existing app. Do not uninstall or clear storage. Private saves are removed when the app is uninstalled.

## How multiplayer works

The host's campaign leads. Guests keep character gains, gold and gear. Joining a later act does not unlock it in a guest's solo campaign. Guest waypoints, quests and difficulty unlocks stay separate. This does not roll back progress previously saved by older builds.

A running LAN session accepts one character per joining device if a seat is free, up to eight players. Match difficulty eligibility and character mode. The host must stay online. Catch-up takes longer in longer games. Once the host reaches the 32 MiB replay history limit, play continues but late joins and reconnects stop for that session.

Dynamic split-screen is the default. With multiple local players, the first active player on each device can select **Settings → Map and Interface → Always Split**. Other devices keep their own preference.

## Classic limits

Classic saves and stashes use `save/classic-lod/`. Resurrected keeps `save/`. Keep the two sets of game data in separate installations. Classic excludes the Warlock, Terror Zones and Resurrected-only items, runes, runewords and modes. Other Classic patches and languages remain unverified.

## Atmosphere and maps

- **Light sources.** Campfires and torches pulse at different rates. Light pools overlap more smoothly, with fewer hard edges and less visible banding. Projectiles use their own light colours and flicker settings, so a fireball casts a warm glow while ice spells cast blue light.
- **Day and night.** Outdoor brightness changes gradually through a 12-minute cycle. Area lighting and available daytime and nighttime sounds help distinguish locations.
- **Weather.** Rain builds and fades, storms darken the landscape and thunder follows lightning. Snow drifts in suitable Act V areas. Roof coverage reduces precipitation indoors.
- **Shadows and buildings.** Animated character silhouettes follow movement and equipment. Roofs and walls fade more selectively as you walk behind them, especially around larger buildings in Harrogath.
- **Local graphics settings.** Choose Performance, Classic or Enhanced for lighting, shadows and weather. Players can use different profiles in the same LAN session. The Classic graphics profile is independent of which game files you use.

The map seed selects one of four Rogue Encampment layouts. Lut Gholein also has two possible exits, north and west. Different seeds can put the exit on different sides of town. Starting another character does not guarantee a different exit.

Blood Moor now connects to the selected gate. Where the river crosses the boundary, it continues into the wilderness with a bridge to the other bank. Trees and terrain fill the exposed corners beside the camp. Low walls and rock formations are spaced farther apart to leave wider paths. Fewer Fallen camps and smaller groups give zombies and Quill Rats more room in the opening area.
