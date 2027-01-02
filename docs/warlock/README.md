[Sanctuary Unbound](../../README.md) / Development preview

# Warlock Graphics Generator

[▶ Watch the 3-minute Warlock showcase on YouTube](https://www.youtube.com/watch?v=5cFCrkM8Pec) · [Weapon attacks](https://www.youtube.com/watch?v=5cFCrkM8Pec&t=55s) · [25 skills](https://www.youtube.com/watch?v=5cFCrkM8Pec&t=84s)

**One run cycle, two angles, 16 loadouts.** Watch the Warlock go from empty hands to Ancient Armor, a Crown, a Broad Sword and a Codex. Both views use the same animation timing. The equipment changes together so you can follow the book, weapon and shield from both angles.

<p align="center">
  <img src="warlock-run-small.gif" width="576" alt="Warlock running toward the camera and diagonally left through an unarmored start and 15 armor sets, with equipment names below">
</p>

[Open the full-size animation](https://raw.githubusercontent.com/RoesMeister/sanctuary-unbound/main/docs/warlock/warlock-run.gif)

## How does he fit beside the original seven?

![Eight classes standing on grass in the same light, with the Warlock fourth from the left](warlock-lineup.png)

The Warlock is **fourth from the left**. All eight characters share the same ground, lighting and scale. Look at the dark cloth beside the metal shoulders, the red trim and the silhouette against the grass.

## From your installation to classic sprites

This experimental Windows tool reads the Warlock assets from your own compatible **Diablo II: Resurrected** installation from Steam or Battle.net. Classic Diablo II and Lord of Destruction alone do not contain those assets.

| Output | What it does |
| --- | --- |
| Character DCC files | Store animation frames for the body, armor, helmets, weapons, shields and books. |
| COF files | Set the drawing order for the equipment layers as the character moves. |
| Spell DCC files | Show pixel-art interpretations of the effects. Other engines may need their own paths, timing and placement rules. |

The latest 75 px test pass reduces isolated off-color pixels on armor and clothing. It also adjusts the Bone Helm, spear, books and shields. These captures come from a local test build. This page contains preview images only.

## Help us check the details

Spot a hand coming through a shield or a helmet clipping into hair? [Tell us which item, direction and animation frame you saw](https://github.com/RoesMeister/sanctuary-unbound/issues). A cropped screenshot or short clip helps. Please leave game files and personal paths out of reports.

## Credits

Thank you to **The Phrozen Keep Discord community** for sharing rendering techniques and giving detailed feedback on the sprite work. Special thanks to **Legbreak**, **nugwa** and **derekplus | Medalmonkey** for helping refine the Warlock sprites.

[Project roadmap](../../ROADMAP.md) · [Current release](https://github.com/RoesMeister/sanctuary-unbound/releases/latest)
