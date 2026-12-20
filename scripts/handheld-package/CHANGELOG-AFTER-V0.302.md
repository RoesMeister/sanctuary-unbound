# Sanctuary Unbound release history

## v0.602

[Release notes](https://github.com/RoesMeister/sanctuary-unbound/releases/tag/v0.602) · [Current save migration guide](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/install/INSTALL.md#handheld-save-migration)

- Open character statistics and death history from the save screen. Confirm Hardcore before starting.
- Configure loot beams and sounds separately. Belt columns refill independently.
- Updated controller assignments, split-screen menus, summon spacing, map markers and battery display.
- Fixed missing corpses after reloading. Added separate LAN logs to help diagnose disconnects.
- On PortMaster, use `Diablo II - Sanctuary Unbound.sh` with `ports/sanctuaryunbound/`. Older entries below describe the paths used at the time.

## v0.601

[New characters and demo mode start beside the campfire again.](https://github.com/RoesMeister/sanctuary-unbound/releases/tag/v0.601)

## v0.600 | Sanctuary Unbound

Sanctuary Unbound is the new name for Diablo II Reimagined, an unofficial Diablo II port for PC and handhelds. Bring your own Diablo II: Resurrected data. This beta is independent of Blizzard Entertainment. The PortMaster installation folder is now `ports/sanctuary_unbound/`.

**Upgrading on handheld?** Close the game and back up the entire `ports/diablo-ii/save/` folder. Install the new port, copy the backup into `ports/sanctuary_unbound/save/`, and copy over `data.zip` and/or `data/`. Confirm that your characters and stash load before removing the old installation. If the new folder already has saves, back up both folders before copying. Desktop users can keep their existing installation directory, game data and saves.

- Hardcore in solo, local co-op and LAN, with a record of fallen characters.
- Experimental PvP and ear trophies.
- Optional uncompressed `data.zip` for easier copying. Loose files still work and take precedence.
- Run button Hold or Toggle, compact performance display and improved potion-slot selection.
- Windows x64, PortMaster ARM64, and experimental Linux Desktop x86-64 builds.

Start LAN with all devices in the lobby and on the same release. Joining or reconnecting from a separate device after the game starts is planned for a follow-up.

### Desktop upgrades

Keep your existing installation folder. Windows and Linux continue to use `save/` in that folder. The first regular Windows launch with existing saves copies the files into `save-backup-v0.600/` once. Make an independent backup before updating. Keep the existing desktop filenames for compatibility with shortcuts and the previous updater. Download the full archive for new artwork and illustrated instructions.

### Also in this build

- Start + Select fallback and earlier startup logging on handhelds.
- Updated potion refill allocation, shop price display and game-session reset for the Cow Level portal.
- New DII artwork, Steam library images and Windows icon.
- For a three-device LAN test, host a lobby, connect both handhelds and then start the game. Use v0.600 on all devices.

## Earlier development notes


- Reset town areas when starting a new game so portals from the previous session do not remain visible.

- Give compared item descriptions flexible vertical space and keep sale prices near the top.

- Reserve backpack potions across belt refill timers so a single potion starts only one timer.

- Add Hardcore character creation to solo, local co-op and LAN Story games. Hardcore deaths are permanent. Fallen characters remain in the picker with their class, level, act, kills and play time. Local Hardcore has separate shared stash storage.
- Add experimental PvP hostility to the multiplayer pause menu. Declare hostility in town at level 9 or higher. Eligible player kills drop an ear with the defeated character's name, class and level.
- Update the LAN protocol for synchronized hostility commands. All devices in a LAN game need the same build.

- Match the classic base player walk and run speeds at 100%.
- Windows checks GitHub Releases in the background and asks before downloading or installing an update. Test releases are opt-in. The update prompt asks LAN players to use the exact same version on PC and handheld.
- **v0.6 game data option.** Load the Resurrected export from one uncompressed `data.zip` on Windows and ARM64. Loose files still work and take precedence over matching ZIP entries. On one handheld with the same SD card and assets, measured loading went from **6.66 s to 5.31 s** (1.35 s faster, about 20%). Both setups ran at about 60 FPS once in play.
- Add a per-character Run Button setting in Gameplay. Hold keeps the existing behavior. Toggle switches between walking and running with a single press, using Always Run as the starting pace.
- Add a compact performance display with only FPS and logic time in the upper-right corner. Keep the existing detailed display available.
- Apply linear filtering when shrinking the game view, including on 640×480 displays with scanlines disabled, to preserve thin text strokes.
- Make potion shortcuts use the fullest eligible belt stack, with ties resolved from left to right. A directional belt shortcut chooses the potion family in that slot.
- Keep Anya's temple portals at fixed positions for the session so revisiting the area cannot stack additional red portals.
- Limit the Harrogath hall cutaway to the interior floor tiles so it no longer exposes unpainted areas under the surrounding roof.
- Restore the original loading door size, centered on the screen.

- Reuse the split-screen HUDs along the bottom of the shared view. At three players, the host has the solo HUD on the left and the two guests share the two-player HUD on the right. At four players, both groups use the two-player HUD.
- Show character names above local and LAN players and beside their full-map markers. Fall back to the Necromancer portrait for the Warlock when his own portrait is unavailable.
- Increase default text and automap scale in split views. Save personal map and tooltip sizes per character, with separate host settings for shared views.
- Use consistent text sizes and fixed value columns in split-screen pause menus. Show larger controls and option help below the settings, and increase the size of loot labels and names in split views.
- Show two complete solo HUDs side by side when two players share a single camera.
- Draw split-screen player names, party labels, belt counts and item details on whole output pixels where the display and graphics settings support it.
- Allow any local co-op seat to claim a controller or either free keyboard layout. Keep the mouse with the arrow-key layout in multiplayer.
- Let a disconnected lobby seat reclaim its character. Suppress duplicate join presses when Windows exposes one controller through two input paths.
- Use the Video menu’s text size across pause settings, enlarge the left-side descriptions, and make the brightness pentagram a near-black reference at normal brightness.
- Scroll books and quest text with the right stick. Players using a stickless controller or keyboard can scroll NPC text with left and right while up and down select dialogue options.
- Allow the first player to leave and rejoin local co-op while another local player continues. Improve the split-screen party list and use character head sprites when portrait files are missing.
- Add Stickless Controller to Button Mapping. Walk with the D-pad, hold LT for belt slots, or hold LB for mana, life, skill-set switching and weapon swapping.
- Add PlayStation face-button symbols to the controller diagram, HUD and button prompts.
- Pass LAN host controls to the earliest-joined remaining player on the host device when the current host character leaves. End the session when the last player on that device leaves.
- Give the full automap and minimap independent sizes. Keep the mouse with the arrow-key player in larger local co-op groups, and slow down the idle previews in the character selection menu.
- In local campaign sessions, guests can save and leave independently. A free controller can choose an eligible existing character and join the same session.
- Let a local controller join or rejoin a running LAN campaign while the host is the only connected device.

- Restore the controller diagram and button callouts in Controls. Use RB to open Button Mapping and LB to return. Controller Style switches between Nintendo and Xbox, and the diagram updates to match. Per-character remaps now apply in single-player as well as local co-op.

- Show Gamepad, Button Mapping and Keyboard tabs before and during a game. Both directions on the left stick can switch tabs.

- Restore the Windows mouse pointer and click-to-walk with a controller connected. Left-click also selects buttons on the main menu and entries in the solo character list.

- Use Diablo II Reimagined as the window title, including in the Windows Alt+Tab switcher.

- Restore two local players on one keyboard. Player 1 uses WASD and joins with Enter. Player 2 uses the arrow keys and joins with Right Ctrl or Numpad Enter.

- Remap keyboard controls separately for each local player in the Keyboard tab. Settings are saved in `save/keyboard-map.txt`. Duplicate keys are flagged, each layout can be reset independently, and gameplay hints use the active keys.

- Use both assigned keyboard layouts in solo play. With two players on one keyboard, the WASD seat stays on the left and the arrow-key seat on the right. The right seat can cast its first two skills with the mouse buttons and select its skill bank with the wheel. Both layouts can assign keyboard shortcuts for potion types, skill banks, weapon swaps and pause.

- Use round crops of original zone presets beneath each class in the multiplayer lobby, including the Summoner platform with original rune and tome sprites for the Sorceress.

- Use consistent gold menu text and keep labels and values at the same size within each pause menu page.

- Stamina shrines show their overhead symbol and shrine timer. Stamina potions keep their own effect timer.

- Prioritize explicitly selected ground loot and walk to that exact drop when it is beyond pickup range.

- Act III Iron Wolves now accept one-handed swords and shields. Bows from older saves remain removable and no longer grant bonuses to Iron Wolves.

- Spawn the five captive soldiers at each Frigid Highlands prison, let them walk through their rescue portal, and remove the portal after they leave.

- In Harrogath, keep the roof below the stash visible from the street and cut away the upper part of the northwest hall when a player enters.

- Matched the death penalty switches to adjacent Gameplay settings and added localized descriptions of the original gold, equipment, and XP rules.

- Fixed a crash in Pause > Settings > Gameplay when selecting an option without a help description, including the death penalty settings.
- Keep personal stash tabs and gold with their owning character in LAN games. Account-wide shared tabs are excluded from LAN character transfers.

- Added individual LAN departure in the personal menu, with a synchronized removal and a checkpoint for the departing character. New monsters scale to the remaining player count.
- Use the host character's act and shared quest gates for LAN world setup.

## V0.405 (Windows and ARM64 LAN test builds)

- Added up to four local players per widescreen device in LAN lobbies while keeping the eight-player session limit and the two-player device limit at standard screen widths.
- Enabled paired dynamic views and personal, non-pausing menus on LAN devices with multiple local players.

## V0.404 (local SD-card build)

- Added widescreen local co-op for three or four players. With three players, the host has the left view and the other two share the right. Four players form two dynamic split-screen pairs.
- Kept a two-player maximum in the local menu at the standard screen width.
- Added independent live player menus for local co-op. Players can keep playing while someone else changes personal controls or loot options. Shared session options remain host-controlled.
- Store controller mappings, always-run, and secondary-slot switch mode with each character. Loot settings use the existing personal profiles.

- Save the secondary-slot Hold or Toggle preference per character, with the old device-wide preference as the fallback for older saves.

## V0.403 (local SD-card build)

- Split the existing two-player view immediately along the middle when either player opens a personal panel, dialogue, or waypoint screen.

## V0.402 (local ARM64 test package)

- Added two saved sets of four skill assignments per character. Hold L3 for the secondary slots by default, or select Toggle in the pause settings. The HUD marks and displays the active slots.
- Made Town Portal assignable from the skill tree or button panel. It uses a scroll or tome charge through the existing portal rules.

- Removed repeating vertical seams from the stone filler on both sides of the widescreen HUD.

## V0.401 (local SD-card build)

- Localized pause-menu labels and toggle values, selected character and stash controls, and new inventory, save and character notices across the supported interface languages. Restored translated controller hints after the Select-to-Start binding change.

- Translated pause-menu help and screenshot and recording status messages, plus controller remapping, character creation, and stash tab prompts.

- Added an English LANGUAGE label alongside the active language’s label in the title menu and language picker.

## V0.308 (local SD-card build)

- Centered the title logo and menu controls in widescreen and scaled the original backdrop proportionally to fill the screen.

- Added Always Show Socketed Gear as a per-profile loot-filter option. Custom rules take priority over the exception.

## V0.307 (local SD-card build)

- Added a stash name row under the tabs and an on-screen editor for personal and shared tab names with a dedicated picker for optional item icons, letters, or digits. Unnamed tabs use Stash 1, Shared 1, and so on.

- Moved item details and comparisons into the middle column for single-player layouts with enough space, including inventory, stash, shops and mercenary equipment.

- Extended the single-player HUD across widescreen displays, with native-size orbs at the sides and the belt centered. X and Y move into the bar when there is room for both slots, and the skill button labels sit above the lower edge and use brighter green, red, blue and yellow for the four face buttons.

## V0.306 (ARM64 test ZIP)

- Fullscreen detection prefers the monitor desktop mode on compositors such as Sway. The launch log records the desktop, initial output, and logical sizes.

## V0.305 (ARM64 test ZIP)

- Fullscreen startup detects wide displays and extends the gameplay view horizontally up to 16:9. The original 4:3 layout remains the baseline, the single-player HUD stays centered, and recorded frames preserve the aspect ratio.
- Moved the launcher and game folder to the archive root and added the PortMaster ROM-directory lookup from the earlier launcher structure.

## V0.304 (local SD-card build)

### Act III map

- Added a gold quest marker for the discovered, unused Gidbinn altar on both map views.

- Open: a straight black terrain edge is visible outside the Flayer Dungeon in Flayer Jungle. The current DarkMud fallback fills gaps inside the jungle rectangle only. Reproduce the entrance and inspect the zone boundary before changing terrain or collision. Compare with the similar report outside Spider Cavern.

### Combat retests

- Added an opt-in open arena to the local skill test and reported skill use counts on timeout. The original fixture let layout and pathing interfere with close-range attacks and pets.
- Ran all 17 remaining rounds individually. On open ground Andariel went down to Leap Attack, Whirlwind, Charge, Clay Golem, Blood Golem, Iron Golem, Spirit Wolf, Dire Wolf, Grizzly, Goatman, and Blade Warp. Blade Warp already dealt damage in the original fixture. These runs show that the attacks can connect. They do not measure exact damage per hit.
- Static Field reached its 1 HP floor on Normal. Frozen Armor, Teleport, and Energy Shield spent most of the fight on normal attacks. The Blaze bot stayed near the boss instead of leading it through the fire, and the encounter did not reliably exercise Chilling Armor against a ranged attacker.
- Applied Blaze's movement-speed bonus from the skill data while the buff is active. At skill level 20 it adds 40% skill movement speed.
- The local effects suite passed. It checked the three ice armors' level-one defense and duration, Frozen Armor's cold status, Shiver Armor's 6–8 cold damage and 100-frame chill, Chilling Armor's return bolt with 8–10 base cold damage, Blaze's two damaging trail patches, Static Field's difficulty floors, and Energy Shield's absorption and expiry at low mana.
- Still open: Shiver Armor currently reacts to damaging melee hits and needs to react to in-range melee misses as well. Exact hit damage and secondary-effect parity for the individual summons and movement attacks, Blaze damage over a full burn, Chilling Armor's actual impact, and Energy Shield ordering against resistance in a mixed incoming hit also remain open.

## V0.303 (local SD-card build)

- Corrected monster projectile damage inheritance. Projectiles now use the source-damage fraction in the game data instead of inheriting the full normal attack by default.
- Applied the missile damage scale to direct elemental attacks, including Diablo's lightning. Willowisp projectiles now include their configured lightning damage.
- Removed duplicate curse amplification for certain physical projectiles and the forced one-point health loss on otherwise zero-damage missile hits.
- Checked the shared calculations against 752 Resurrected monster records and 88 distinct projectile references. ARM64 compilation passed. Individual boss attacks, poison clouds, and multi-stage attacks still need gameplay verification.

### Combat and trap audit

- Matched all 240 Resurrected skill-tree entries across the eight classes to their port skill identifiers. This checks registration. Individual casts, normal attacks, hits, damage and effects still need runtime verification.
- Death Sentry now spends one shot on either one eligible corpse or one lightning bolt. Corpse damage uses average base life before monster bonuses, with level-dependent physical and fire radii. Its lightning synergy increases the upper damage bound. Charged Bolt Sentry reads its base bolt count from the skill table.
- Chest lightning, firebolt, poison and nova now use the difficulty skill bonus. Chest lightning uses Chain Lightning damage, and poison uses the source rate and duration. Checked expected base damage on Normal, Nightmare and Hell against the exported tables.
- Checked both floor-spike object definitions for their trigger handler and damage multiplier. Dungeon trap activation, collisions, secondary effects, and other trap variants still need in-game verification.
- Table checks and whitespace checks passed. The local ARM64 syntax check could not complete, so compilation of these edits is unverified.

### Combat and trap runtime checks

- Compiled a local Windows test executable and ran 210 automated solo combat rounds across all eight classes. 204 defeated Andariel within the time limit. Six rounds timed out. Against a zombie, Frozen Armor, Blaze, Teleport, Energy Shield and Dragon Flight completed their rounds. Static Field lowered both targets to low life, as expected from a skill that cannot finish a target. Support rounds can include normal attacks. Individual passives, exact skill damage and secondary effects still need dedicated assertions.
- Tested the lightning, firebolt, poison and nova chest effects in all three difficulties. All 12 cases emitted the expected projectiles, reached the player and stayed idle with the target out of range. Poison applied a duration of 300, 360 or 440 frames. Both floor-spike variants triggered on contact in the Arcane Sanctuary fixture and dealt damage within the expected range.
- Fixed chest nova rings stacking several lightning hits on the same target. Projectiles from one ring now share a hit group. The regression test passed at all three difficulties, with the damage bounded to one hit after resistance.
- Ground fire, summoning traps, full poison tick damage and exact per-skill Resurrected comparisons remain open. No release package or SD-card changes.

### Extended combat and trap verification

- Ground-fire variants 5 and 7 each spawned both fire objects. Removed repeated HP loss from those objects to match the traced classic chest handlers. Both variants left HP unchanged across the full local test. Direct ground-fire comparison in Resurrected remains open. [Classic object handler reference](https://raw.githubusercontent.com/psi29a/d2decomped/main/docs/research/re/objects.md)
- Both summoning trap handlers waited for the scheduled event and spawned one or two monsters. They now choose the matching local monster variant, verified with Burning Dead (skeleton5) in Stony Tomb Level 1.
- Chest poison now applies resistance to the per-frame rate before converting to HP. One isolated application ran for the full 300, 360 and 440 frames on the three difficulties and matched the calculated total in each resistance fixture.
- Compared base physical and elemental values and elemental durations for all 240 skill-tree entries at ten level boundaries and sample levels. All 2,400 fixtures matched the Resurrected tables. Also checked 235 passive formula results at five levels across the 30 rows marked passive.
- Natural Resistance now applies its fourth stat, poison resistance. Throwing Mastery now applies its pierce and quantity conservation stats, and Double Throw uses the conservation roll for each hand. Local tests verified the level-20 bonuses, quantity behavior in the off hand, Iron Skin defense, and Warmth mana regeneration.
- Exact post-hit damage with equipment and synergies, critical replenishment for Throwing Mastery, and individual effect application for the rest of the skill tree remain open. Local Windows tests passed. No release package or SD-card changes.

### Equipped combat, synergy and skill-effect checks

- Checked 495 elemental damage, physical damage and duration synergy cases against the Resurrected tables. Fixed truncated formulas for Ice Bolt and Fire Trauma. All 495 cases matched after the fix.
- Preserved fractional elemental damage through synergy and mastery calculations. Verified Fire Bolt with +skills, hard-point synergies and fire damage gear, then measured both damage endpoints against a resistant enemy with resistance-piercing gear. Also verified combined weapon and off-weapon damage with an equipped axe.
- Throwing Mastery now resolves critical throws once and restores quantity without exceeding the stack limit. Normal Throw and both-handed Double Throw paths were checked for consumption, conservation, critical damage and replenishment. [Blizzard's Throwing Mastery notes](https://news.blizzard.com/en-us/article/23788293/diablo-ii-resurrected-patch-2-4-ladder-now-live)
- Corrected ranged Crushing Blow to halve the life fraction instead of the proc chance and apply it before ordinary weapon damage. Tested normal and modified targets, positive and negative physical resistance, and multiplayer life scaling. [Crushing Blow rules](https://classic.battle.net/diablo2exp/items/magic.shtml)
- Ice Blast and Glacial Spike use cold resistance and difficulty for the freezing effect. Cold-immune targets do not receive it, and boss targets tested are chilled instead of stopped. Glacial Spike splash now uses equipment resistance piercing. Corrected the order of Cyclone Armor and elemental resistance for enemy missiles, and restored the caster defense bonus and expiry for Cloak of Shadows.
- Verified selected secondary effects across all eight classes, including Inner Sight, Battle Orders, Holy Shield, Amplify Damage, Poison Nova, Cloak of Shadows, Cyclone Armor, Psychic Ward, Ice Blast and Glacial Spike. The local Windows fixture passed with zero failures. Individual effects and damage combinations for the rest of the skill tree still lack dedicated gameplay assertions. No release package or SD-card changes.

### Ranged conversions and active skill effects

- Corrected Magic Arrow, Fire Arrow, Cold Arrow and Lightning Bolt to convert weapon damage after the critical roll and before resistance, using the missile table's conversion values. Magic Arrow adds its flat bonus ahead of enhanced damage and still uses no arrows. Guided Arrow now combines its bonus with other enhanced damage. Verified non-piercing Guided Arrow, piercing Lightning Bolt and Lightning Fury, and the lack of conversion on Ice Arrow. [Amazon conversion rules](https://theamazonbasin.com/wiki/index.php/Magic_Arrow)
- Enchant now applies its attack-rating bonus and carries fire damage through weapon projectiles. Tested its cast and attack mastery multipliers, expiry and a real hit against fire resistance. [Enchant reference](https://d2r.org/mechanics/enchant)
- Static Field now keeps low-life targets alive while retaining fractional damage up to HP rounding. Verified its Normal low-life result and the Nightmare and Hell stopping thresholds. Verified Energy Shield's mana cost and depletion at 20 hard Telekinesis points, and Bone Armor's absorption of the physical part of an incoming projectile.
- Fade now includes poison resistance, physical damage reduction and reduced curse and shrine durations. It and Burst of Speed replace each other. Verified level-20 bonuses and separate physical and elemental damage in a mixed incoming projectile calculation. [Fade reference](https://www.theamazonbasin.com/wiki/index.php/Fade)
- Local targeted tests passed, including the previous 2,400 skill-table, 495 synergy and 235 passive formula cases. Re-ran 210 combat rounds with a fixed seed. The pre-change executable and current code each finished 192 rounds, with the same 18 timeouts. Those rounds remain open for isolated diagnosis. Exact damage and effects for every remaining skill and gear combination are still unverified. No release package or SD-card changes.

### Individual combat reruns

- Re-ran all 18 previously timed-out rounds individually with debug output. Shiver Armor finished within the limit on its isolated rerun. The other 17 timed out again. Static Field reached 1 HP as expected. Ten rounds again recorded zero damage to Andariel, and six other rounds recorded partial damage. Further diagnosis remains open.
- Compiled and verified the V0.303 ARM64 executable, then installed it on the existing SD card. Verified that all 26 files in the save directory retained their hashes.

### Act IV boss gameplay after V0.408

- Diablo's cold touch now chills players instead of locking movement and attacks. Cold resistance reduces the duration, and Diablo's close-range attack selection sees existing chill.
- Restored the unobstructed ranged Bone Prison roll in solo Hell. The previous condition also suppressed it on Hell. Diablo's nearby-player count now includes up to eight actual players.
- Hadriel's passage remains open before the optional Hellforge quest. The separate Bone Prison cast targeting a Town Portal still needs work.
- The fortress foreground arches fade near a player when they obscure the player, Deckard Cain or their mercenary. Verified the fade at Cain in a before-and-after Windows capture.
- The belt shows backpack reserves and active refill seconds in separate potion boxes directly above their slots. Effects grow leftward. Opening inventory pauses automatic belt refill and pickup-to-belt stacking while manual placement remains available.
- Empty belt slots refill with the strongest available potion in their assigned family, then fall back to the remaining tiers. Occupied slots still stack identical potions and combat refills remain one potion per slot per ten seconds.

### Pickup, controls and death after V0.411

- Selecting distant ground loot and pressing action makes the character approach it before trying to pick it up. Manual input, an enemy in melee range, or a blocked approach cancels the walk.
- Hold/Toggle for secondary skill slots now lives under Controls alongside Button Mapping.
- Gameplay settings independently toggle gold loss, equipment recovery, and Nightmare/Hell experience loss. Unrecovered equipment persists in the save and returns to town after reloading, including equipment from multiple corpses.

### Shop and belt HUD after V0.412

- Shop inventory can drop items with RB and swap a held purchase with an inventory item. The held item can then be sold with X on the vendor side. A purchase with no possible backpack placement or swap drops at the player.
- The four belt refill boxes only appear during an active refill with a matching backpack potion. Each displays an animated clock and the pending/reserve count.
- Town Portal uses the original skill icon from the generic skill sheet. The Hold/Toggle setting for secondary slots is under Gameplay.
- Belt refill clocks reveal the potion icon clockwise from the middle and show only the number left to refill. Empty slots require manual placement; occupied slots stop when matching stock runs out and restart when it returns.
- Potion Auto-Fill in Gameplay selects Strongest or Same Tier. Belt slots preserve mixed tiers and their manual assignment across saves. Filling a full slot with another potion changes the assignment when the displaced potions fit in the backpack. Looted potions enter the backpack so they use the same timed refill as bought potions.
