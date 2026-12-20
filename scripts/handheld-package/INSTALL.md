# Install Sanctuary Unbound

Sanctuary Unbound is an unofficial Diablo II port. You need your own game files. **Upgrading? Back up the entire save folder before installation.** See [Updating an existing installation](#updating-an-existing-installation).

**First install?** Export the game data once on a Windows PC. Choose [loose files](#4-install-on-your-platform) for the simplest setup or [one data.zip](#optional-single-file-game-data) for an easier transfer. Both methods work on all three platforms.

[Downloads](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) · [Linux Desktop](INSTALL-LINUX.md) · [Steam artwork](#optional-steam-shortcut-and-artwork) · [Voices](#optional-in-game-voices) · [Convert cutscenes](#optional-cinematics) · [Record gameplay](#optional-gameplay-recording)

**Two different ZIPs** — The release archive contains the port. You create `data.zip` yourself from your game files. Never rename the release archive to `data.zip`.

## 1. Get the software

- Install your own copy of Diablo II: Resurrected on the PC you will use for the export. [Diablo II: Resurrected on Battle.net](https://us.shop.battle.net/en-us/product/diablo_ii_resurrected)
- Download the Windows build of CASC Modern from the author's release page. The steps below use version 0.4.0. [CASC Modern releases](https://github.com/TrayHard/casc-modern/releases)
- For a handheld, install PortMaster if your firmware does not already have it. [Official PortMaster setup guide](https://portmaster.games/installation/installing-portmaster/)
- Under **Assets**, download the archive for your platform. Skip the two **Source code** links. Use the [PortMaster ARM64 ZIP](#portmaster-handheld) for your handheld, Windows x64 ZIP for Windows or Linux x86-64 archive for Linux Desktop. The downloads contain the port. The game data comes from your installed copy.

## 2. Open your copy of Resurrected

1. Close Diablo II: Resurrected.
2. Open CASC Modern and select **Open storage…**.
3. Select the game installation folder itself, where you can see both `.build.info` and `Data`. The app will then show a virtual folder tree.
4. Open `data` and locate `global`, `local` and `hd`. On some installations these appear under `data/data`.

![CASC Modern with Open storage, the folder tree and the Windows export folders highlighted](casc-raw-overview.png)

![The Data folder and .build.info file in the installed game directory](resurrected-install-folder.png)

## 3. Export the folders

Create an empty folder on your PC, for example `C:\Sanctuary Unbound\data`. This is a working copy, separate from the installed game. Use **Export folder…** on each listed folder and choose a staging destination. Before copying, check which parent directories CASC Modern created. Arrange the exported folders inside your working copy as shown below. If CASC Modern shows the extra level pictured above, start at `data/data/` in CASC Modern. The destination paths stay the same.

| Folder in CASC Modern | Path under your exported `data/` folder |
| --- | --- |
| `data/global` | `global/` |
| `data/local` | `local/` |
| `data/hd/global/excel` (optional) | `hd/global/excel/` |
| `data/hd/global/sfx` (optional) | `hd/global/sfx/` |
| `data/hd/ui` (optional) | `hd/ui/` |

![CASC Modern showing Export folder in the context menu and its location next to the file list](casc-menu-overview.png)

The legacy folders are the base installation. With the optional HD folders omitted, the port uses the available legacy game data and may fall back on graphics or audio. The HD Excel folder provides updated game tables. The two optional Warlock sprite files are listed separately below.

Keep the files and subfolders inside each export intact. The finished path to the Act I palette should end in `data/global/palette/act1/pal.dat`, with exactly one `data` folder above `global`.

### Optional in-game voices

Skip this step if you only want translated text. Keep the usual `data/local/` export from step 3. The game uses one voice set at a time, independently of the text language.

1. Install the spoken language you want in your own copy of Diablo II: Resurrected. Reopen the game files in CASC Modern.
2. Look for a path ending in `locales/audio/dede/data/local/sfx/` for German. For another language, choose its folder under `locales/audio/` instead of `dede`. Export the voice files to a temporary folder.
3. Back up any existing loose voices. Copy the **contents** of that `sfx` folder into `data/local/sfx/` inside the port folder, preserving the subfolders. On handheld, use the [port folder for your ZIP](#portmaster-handheld). On desktop the `data` folder goes beside the executable.

For example, Akara's file should end up at `data/local/sfx/act1/akara/aka_act1_gossip_01.flac`. Leave gameplay audio in FLAC format. Do not copy the enclosing `locales/` or `dede/` folders into the port.

**Already using data.zip?** Keep the archive and place the loose `data/` folder beside it. Only matching files are overridden. To revert, remove the added files and restore any loose files you backed up. For a single archive, merge the voices into your exported `data/` folder before [packing it](#optional-single-file-game-data).

For [cutscenes](#optional-cinematics), use the matching language's video audio track during conversion if available. The gameplay voice files do not change cutscene audio.

## 4. Install on your platform

### PortMaster handheld

Download [sanctuaryunbound.zip](https://github.com/RoesMeister/sanctuary-unbound/releases/latest/download/sanctuaryunbound.zip) for ARM64 handhelds. If you have played before, [back up your saves and check the migration steps](#handheld-save-migration) first.

| Item | Location on the games card |
| --- | --- |
| Launcher | `ports/Diablo II - Sanctuary Unbound.sh` |
| Port folder | `ports/sanctuaryunbound/` |
| Loose files | `ports/sanctuaryunbound/data/` |
| Packed game data | `ports/sanctuaryunbound/data.zip` |
| Saves | `ports/sanctuaryunbound/save/` |
| Log | `ports/sanctuaryunbound/log.txt` |

Choose **one** installation method.

- **Automatic** — Copy the unopened port ZIP into [your firmware’s autoinstall folder](https://portmaster.games/installation/installing-ports/) (often `ports/autoinstall/`). Launch PortMaster on the handheld to install it. Shut down before returning the card to your PC.
- **Manual** — Extract the archive. Copy `Diablo II - Sanctuary Unbound.sh` and the `sanctuaryunbound/` folder side by side into the existing `ports/` folder on your games card.

Copy your exported `data/` folder or your [packed data.zip](#optional-single-file-game-data) into your port folder. Safely eject the card and launch **Diablo II – Sanctuary Unbound** under **Ports**.

### Windows PC

1. Extract the Windows ZIP into a permanent folder you can write to. Keep the executable, DLL and updater files together.
2. Copy your exported `data/` folder or [data.zip](#optional-single-file-game-data) into that folder.
3. Start `Sanctuary Unbound.exe`.

### Linux Desktop (experimental)

Follow the [Linux setup guide](INSTALL-LINUX.md). Put the same data beside `Sanctuary Unbound.sh`.

![Where to put loose data or data.zip on a handheld and Windows](install-layout.svg)

**Game cannot find its files?** Check for an extra directory. The correct path is `data/global/palette/act1/pal.dat`, including inside the ZIP. Avoid `data/data/global/`. On handheld, open `log.txt` in your [port folder](#portmaster-handheld).

## Optional Steam shortcut and artwork

1. Open the Steam desktop client. Choose **Games → Add a Non-Steam Game to My Library**.
2. Choose **Browse**, select `Sanctuary Unbound.exe` on Windows or `Sanctuary Unbound.sh` on Linux, then choose **Add Selected Programs**. On Linux, [use the native launcher](INSTALL-LINUX.md) with Proton disabled.
3. In the Steam Library, open the shortcut's **Properties** if you want to rename it to **Sanctuary Unbound**. Keep the shortcut pointed at the Windows executable or Linux launcher in your permanent installation folder. [Steam Support instructions](https://help.steampowered.com/en/faqs/view/4B8B-9697-2338-40EC)
4. Use the images in **Steam Artwork**. In the Library grid, right-click the game tile and use **Manage → Set custom artwork**. Choose **Library Cover.png** for the tall cover or **Library Tile.png** for a wide tile.
5. On the game's Library page, right-click the header area and use the custom background and logo options. Choose **Library Background.png** and **Library Logo.png**.

The Steam entry launches your local copy. For updates, follow the instructions below.
## Updating an existing installation

Back up your complete save folder first. For a fresh desktop installation choose the Sanctuary-Unbound archive. Reimagined-Port downloads contain the same build with older filenames for automatic updates. Install only one package. If updating manually, extract into your existing installation, start the new launcher and update any Steam shortcuts. Keep save/, data/, data.zip and recordings/ in place. Keep your backup until you have checked your characters and stash.

For LAN use the same release on all devices. A known issue can disconnect players when they travel far apart. Please share both lan-host-*.log and lan-guest-*.log from the game folders when reporting a disconnect.

Close the game and back up the entire `save/` folder to a separate location. If you are updating in place, keep `save/`, `data/` and `data.zip` where they are. Merge the new files into the existing installation. Check your characters and shared stash before removing any backup.

**Launcher update.** Before updating, back up your `save/` folder and the old `Sanctuary Unbound.sh` outside the ports folder. Start `Diablo II - Sanctuary Unbound.sh` and check your characters and stash. Once everything works, manually delete only the old `Sanctuary Unbound.sh` from the launcher folder (`ports/` or `ROMS/Ports/` on muOS). Refresh the games list if both entries appear. Keep the new launcher, game folders, saves and data. Automatic save import leaves the old launcher untouched.

### Handheld save migration

**Already using `ports/sanctuaryunbound/`?** Close the game, back up `save/` and update in place. Keep your existing saves and game data.

**Moving from an older folder?**

1. Back up the entire old `save/` folder and launcher to your PC. Leave the old folder on the card. The launcher checks `ports/sanctuary_unbound/save/` first, then `ports/diablo-ii/save/`.
2. Install `sanctuaryunbound.zip` in `ports/`. Use the included `Diablo II - Sanctuary Unbound.sh` alongside `sanctuaryunbound/`. Do not rename the old folder.
3. Copy `data.zip`, `data/` or both from the old installation into `ports/sanctuaryunbound/`. Copy any recordings, screenshots and optional FFmpeg separately.
4. Launch the game. If the destination save folder is empty or missing and no previous import has succeeded, the launcher copies the first non-empty save folder it finds. The originals stay in place. Verify your characters, stash and settings before removing the old installation.

**Existing saves always win.** The launcher never combines folders. If both old folders contain progress, the `sanctuary_unbound` folder takes priority. To use the other set, back up both and put your chosen complete folder at `ports/sanctuaryunbound/save/` before launching. Slot files belong directly inside `save/`, with no nested `save/save/`. Once an import succeeds, deleting characters will not trigger another import.

**If copying fails**, the launcher stops before starting the game. Keep the original folder, check free space and `ports/sanctuaryunbound/log.txt`, then retry. An interrupted copy may leave a hidden `.save-import.*` folder. This is a temporary copy, not the active save folder.

### Desktop updates

**Windows** — Accept the update prompt only when ready, then exit normally so the updater can replace the program. Automatic updates retain the current executable filename so existing shortcuts keep working. Your characters continue to use the same `save/` folder beside the executable. No manual move is needed for an in-place update.

The Windows build keeps the original backup name. If you have existing saves and no `save-backup-v0.600/` folder, the game copies the contents of `save/`, including loot filter profiles, into `save-backup-v0.600/`. This copy is never refreshed. Custom `D2_SAVE_DIR` locations are excluded. Linked folders are not traversed. Check the backup before relying on it. If needed, close the game, keep the current folder separately and copy the backup files into an empty `save/`. A failed backup is logged in `d2port.log`.

**Linux Desktop (experimental)** — Update in place and keep `save/`, `data/` and `data.zip`. Make a manual backup. See [Linux update requirements](INSTALL-LINUX.md#updates).

**Moving to another folder** — Close the game, install the full archive and copy your entire old `save/` folder and game data into the new installation. Never merge occupied slots. Verify characters, settings and shared stash before retiring the old folder. For fresh artwork or updated guides, extract the full archive. Automatic updates only refresh program components.

**LAN** — Use identical releases. Connect all devices in the lobby before starting. Joining or reconnecting from another device after the game starts is not supported.

## Optional single-file game data

You can copy a single `data.zip` to your device instead of copying the exported folders separately. This avoids creating thousands of separate files on the SD card during setup. In one handheld comparison from the same SD card, measured loading took **5.31 seconds with the ZIP** and **6.66 seconds with loose files**, about **20% faster**. Both stayed around **60 FPS** once in play. Results may vary by device and card.

### Create data.zip with PowerShell on Windows

1. Finish [exporting the folders](#3-export-the-folders). In File Explorer, open the folder that directly contains `global` and `local`. Click the address bar and copy its full path.
2. Find `pack-game-data.ps1` in the extracted Windows release or [open the script on GitHub](https://github.com/RoesMeister/sanctuary-unbound/blob/main/tools/pack-game-data.ps1) and choose **Download raw file**.
3. Open the folder containing the script in File Explorer. Type `powershell` in the address bar and press Enter.
4. **Replace both example paths below with your own paths.** Keep the quotes around paths with spaces.

| Parameter | What to enter |
| --- | --- |
| `-DataDirectory` | Your exported folder containing `global` and `local`. Do not select the original game's installation folder. |
| `-OutputDirectory` | An existing folder outside the exported `data` folder. Its parent folder works well. Do not include the filename. |

```powershell
.\pack-game-data.ps1 -DataDirectory 'C:\Sanctuary Unbound\data' -OutputDirectory 'C:\Sanctuary Unbound'
```

![PowerShell example showing the source folder, output folder and finished data.zip](pack-data.svg)

In this example the result is `C:\Sanctuary Unbound\data.zip`. If that file already exists, the script stops. Keep your previous ZIP somewhere safe or choose another output folder.

### Copy the finished ZIP

| Platform | Where to put the unopened file |
| --- | --- |
| PortMaster | Place `data.zip` directly in your [port folder](#portmaster-handheld) |
| Windows | Beside `Sanctuary Unbound.exe` |
| Linux Desktop | Beside `Sanctuary Unbound.sh` |

### Manual packing and optional files

You can also create the ZIP manually using **Store** or **No compression**. Include the top-level `data/` folder so paths inside the ZIP start with `data/global/` and `data/local/`.

Keep the original export on your PC. A loose `data/` folder still works by itself. With both sources present, the port loads a matching loose file first and uses the ZIP for files missing from `data/`. You can add optional files such as Warlock icons this way. The packer skips `global/video/`. Put any converted cinematics in the loose `data/global/video/` folder. Saves stay in `save/`.

The archive uses the ZIP Store method. This option bundles your files for copying and does not compress them. If the archive exceeds the 4 GB per-file limit of a FAT32 card, use loose files on that card.

## Optional Warlock skill icons and panels

Export these two files from your own Resurrected installation. Place them under the same relative paths inside the port's `data/` folder.

- `hd/global/ui/spells/warlock/waskillicon.lowend.sprite`
- `hd/global/ui/spells/skill_trees/waskilltree.lowend.sprite`

The port uses fallback art when an optional file is missing.

## Optional cinematics

Export the corresponding WEBM video and FLAC audio from your game. Look under `data/global/video` for video and `data/local/video` or `data/hd/local/video` for audio. Check the act subfolders. For Windows conversion, choose a Windows executable build listed on [FFmpeg's official download page](https://ffmpeg.org/download.html).

### Prepare a conversion folder on Windows

1. Extract FFmpeg. Copy `bin\ffmpeg.exe` into an empty working folder. Put the matching video and audio there too. Choose the FLAC track for the language you want.
2. For the Act II example, check that the folder contains the three files pictured below. In File Explorer, enable **File name extensions** so you can see the full names.
3. Click the folder’s address bar, type `powershell` and press Enter. Run **one** command below, according to where you will play. For a different cutscene, change both input names and the output name. The two examples write the same filename, so keep separate output copies if you need both.

![Matching WEBM and FLAC files go into FFmpeg. Only the resulting MPG goes into the loose video folder.](convert-video.svg)

### Desktop cutscenes

For Linux Desktop, try the same conversion on Windows and copy the result beside the Linux launcher under `data/global/video/`. Linux playback still needs testing.

Keep the source resolution. The Act II source tested with v0.500 was 1920×1080 at 24 fps. The Windows build decoded it with MP2 audio. This profile produces larger files than the handheld profile.

```powershell
.\ffmpeg.exe -i act02start.webm -i act02start.flac -map 0:v:0 -map 1:a:0 -r 24 -c:v mpeg1video -q:v 3 -maxrate 12M -bufsize 1792k -c:a mp2 -b:a 192k -ac 2 -ar 44100 -f mpeg act02start.mpg
```

### Handheld cutscenes

Export at 640×360 to reduce decoding work and file size on handhelds.

```powershell
.\ffmpeg.exe -i act02start.webm -i act02start.flac -map 0:v:0 -map 1:a:0 -vf "scale=640:360:force_original_aspect_ratio=decrease,pad=640:360:(ow-iw)/2:(oh-ih)/2" -r 24 -c:v mpeg1video -q:v 5 -c:a mp2 -b:a 128k -ac 2 -ar 44100 -f mpeg act02start.mpg
```

Create `data/global/video/` inside the port if needed. Copy only the resulting `.mpg` there, even when using `data.zip`. The example file is `data/global/video/act02start.mpg` relative to the port folder on every platform. Recognized names include `d2intro.mpg`, `act02start.mpg`, `act03start.mpg`, `act04start.mpg`, `act04end.mpg`, `d2x_intro.mpg` and `d2x_out.mpg`. FFmpeg on the PC is only needed for this conversion step. In-game handheld recording separately uses a compatible FFmpeg from the firmware or next to the port binary.

## Optional gameplay recording

Screenshots and ordinary gameplay work without FFmpeg. MP4 recording uses FFmpeg to encode video and game audio.

- **Windows.** Follow the Windows build links on the [official FFmpeg download page](https://ffmpeg.org/download.html). Choose a build with H.264 (libx264) and AAC support. Extract the archive and copy `bin/ffmpeg.exe` next to `Sanctuary Unbound.exe`. No system-wide install or PATH change is needed when you launch the game from that folder.
- **Linux Desktop (experimental).** Install FFmpeg with libx264 and AAC support through your distribution or place an executable `ffmpeg` beside `d2port`. See the [Linux guide](INSTALL-LINUX.md).
- **PortMaster.** Use a compatible ARM64 `ffmpeg` supplied by your firmware or place one next to the port binary.

In the pause menu, choose **Record Gameplay**, return to the game, and then choose **Stop Recording**. Wait for the save confirmation and open the `recordings/` folder next to the port executable. If the Windows build reports that it cannot save the MP4, first check that `ffmpeg.exe` is next to the game executable.

## First launch and controls

Select a saved character or the campfire card to create one. Open **Controls** to check your assigned buttons. The controller diagram below shows an example layout. If you have only one stick or no sticks, choose the corresponding layout under **Button Mapping**.

![Controller diagram showing the actions assigned to each button](controller-layout.png)

### Default face buttons

Use the physical position to find an action when switching controllers. Custom mappings can change these defaults.

| Position | Xbox | Nintendo | Action |
| --- | --- | --- | --- |
| Right | B | A | Confirm, interact or use Skill 1 |
| Bottom | A | B | Back or Skill 2 |
| Left | X | Y | Swap, sell or use Skill 3 |
| Top | Y | X | Cycle panels or use Skill 4 |

### Character statistics and Hardcore

On the single-player **Choose Character** screen, highlight a save and press the top face button for **Stats**. Use left and right to check attributes, lifetime records and death history. In game, compare your base attributes with equipment bonuses and check the four skills in your active set.

**Hardcore death is permanent.** Check the confirmation before starting. Selecting a fallen hero opens their memorial. Hardcore and regular characters have separate shared stashes.

### Loot beams and sounds

Pause and open **Loot Filter**. Set **Loot beams** for the selected profile.

| Mode | Drops with beams |
| --- | --- |
| Off | None |
| Rare+ (default) | Rare, crafted, set and unique items, runes, runewords, quest items and highlighted drops |
| Magic+ | Everything above plus magic items |
| All gear | Also includes normal equipment and gems |

Hidden items stay hidden. **Loot sounds** adds nearby drop alerts independently of the beam setting. Runes and jewels keep their own sounds.

### Potion refills

Open **Gameplay → Potion Auto-Fill**. Choose **Strongest** to use the strongest compatible potion in your inventory or **Same Tier** to match the belt slot.

Each column reserves one spare potion at a time. Two columns can refill together if you have two suitable potions. Refilling pauses while the inventory is open. In town refills are immediate. Outside town a full refill timer takes about 10 seconds at peace or 30 seconds in combat. The faster rate returns five seconds after combat ends.

[See example drops, lifetime records and a Hardcore memorial](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/screenshots/README.md)

## Windows updates

The Windows port checks GitHub Releases in the background when it starts. Offline play starts normally. If a newer Windows package is available, the updater asks before downloading or installing it. Save and exit when the download is ready. The updater replaces the Windows program files and keeps your saves, settings, recordings and game data.

The updater checks stable releases by default. To include test builds, run the game executable once with `--update-settings` and choose **Yes**. Choose **No** in the same dialog to return to stable releases. For example, open PowerShell in the installation folder and run `& '.\Sanctuary Unbound.exe' --update-settings`.

For LAN co-op, check that every PC and handheld runs the exact same version before joining, including the test build number if applicable. Get the corresponding handheld package from [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases).
