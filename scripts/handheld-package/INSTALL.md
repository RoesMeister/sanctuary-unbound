# Install Sanctuary Unbound

Sanctuary Unbound is an unofficial Diablo II port. You need your own game files. **Upgrading? Back up the entire save folder before installation.** See [Updating an existing installation](#updating-an-existing-installation).

**Choose your game files first.** For original Diablo II with Lord of Destruction, follow the [Classic preparation guide](https://github.com/RoesMeister/sanctuary-unbound/blob/v0.604/docs/install/CLASSIC.md), then install the regular package for your platform. For Resurrected, continue below. Keep the two installations separate.

**First install?** Export the game data once on a Windows PC. Choose [loose files](#4-install-on-your-platform) for the simplest setup or [one data.zip](#optional-single-file-game-data) for an easier transfer. Windows, Linux and PortMaster support both methods. **Android requires an uncompressed ZIP.** [Follow the Android instructions](#android-arm64-experimental).

[Downloads](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) · [Linux Desktop](INSTALL-LINUX.md) · [Raspberry Pi](#raspberry-pi-arm64-experimental) · [Steam artwork](#optional-steam-shortcut-and-artwork) · [Android](#android-arm64-experimental) · [Automap](#original-automap-graphics) · [Voices](#optional-in-game-voices) · [Convert cutscenes](#optional-cinematics) · [Record gameplay](#optional-gameplay-recording)

**Two different ZIPs** — The release archive contains the port. You create `data.zip` yourself from your game files. Never rename the release archive to `data.zip`.

## 1. Get the software

- For the Resurrected export, install your own PC copy of Diablo II: Resurrected from [Battle.net](https://us.shop.battle.net/en-us/product/diablo_ii_resurrected) or [Steam](https://store.steampowered.com/app/2536520/). Both versions work with the same export steps. A community tester confirmed the Steam files on a Powkiddy X55 running ROCKNIX with LibMali.
- Download the Windows build of CASC Modern from the author's release page. The steps below use version 0.4.0. [CASC Modern releases](https://github.com/TrayHard/casc-modern/releases)
- For a handheld, install PortMaster if your firmware does not already have it. [Official PortMaster setup guide](https://portmaster.games/installation/installing-portmaster/)
- Open [GitHub Releases](https://github.com/RoesMeister/sanctuary-unbound/releases/latest) and expand **Assets**. Choose one download below. The examples use v0.604. For later releases, use the version number shown there.

| Device | Download | Start the game with |
| --- | --- | --- |
| PortMaster ARM64 | `sanctuaryunbound.zip` | `Diablo II - Sanctuary Unbound.sh` |
| Windows x64 | `Sanctuary-Unbound-v0.604-Windows.zip` | `Sanctuary Unbound.exe` |
| Linux x86-64 | `Sanctuary-Unbound-v0.604-Linux-x86_64.tar.gz` | `Sanctuary Unbound.sh` |
| Raspberry Pi ARM64 | `Sanctuary-Unbound-v0.604-Raspberry-Pi-ARM64.zip` | [Pi OS Desktop or Batocera](#raspberry-pi-arm64-experimental) |
| Android 8+ ARM64 | `Sanctuary-Unbound-Android-ARM64-experimental-27.apk` | [Install the APK](#android-arm64-experimental) |

Choose the package for your platform. The Classic tools are an optional Windows utility. Skip the source archives and checksum list for normal installation.

## 2. Open your copy of Resurrected

1. Close Diablo II: Resurrected.
   If you installed it through Steam, right-click the game in your Library and choose **Manage → Browse local files** to find the folder for step 3.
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

- [Download the latest PortMaster version for ARM64 handhelds (sanctuaryunbound.zip)](https://github.com/RoesMeister/sanctuary-unbound/releases/latest/download/sanctuaryunbound.zip)
- [View release notes and all downloads](https://github.com/RoesMeister/sanctuary-unbound/releases/latest)

If you have played before, [back up your saves and check the migration steps](#handheld-save-migration) first.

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

### Android ARM64 (experimental)

You need an ARM64 Android device running Android 8.0 or later, the **APK** (the app) and **data.zip** (your own game files). Game data is not included in the APK.

#### 1. Prepare data.zip on your PC

Already using a working, uncompressed `data.zip` on PC or PortMaster? You can reuse it. Check that it includes any [automap files](#original-automap-graphics) or other extras you keep outside the ZIP. Android only imports the archive.

1. Follow [steps 2 and 3](#2-open-your-copy-of-resurrected) to export `global` and `local` from your own copy of Diablo II: Resurrected using CASC Modern.
2. Add any optional files before packing. Use the [Windows packing guide](#create-datazip-with-powershell-on-windows) or select the **data** folder in 7-Zip, choose **Add to archive…**, set **Archive format** to **zip** and **Compression level** to **Store**. Name it `data.zip`.
3. Open the ZIP to check the layout. You should see one `data` folder at the top. Both `global` and `local` must contain files.

```text
data.zip
└── data/
    ├── global/
    ├── local/
    └── hd/        (optional)
```

#### 2. Transfer the files

**Updating?** Install the new APK over the existing app. Uninstalling or clearing app storage deletes your saves. A fresh data import is only needed for a new installation.

1. Download [Sanctuary-Unbound-Android-ARM64-experimental-27.apk](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-Android-ARM64-experimental-27.apk) for v0.604.
2. Connect your phone to your PC by USB, unlock it and choose **File transfer** in the USB notification.
3. Copy the APK and `data.zip` into **Download** on the phone. Leave the ZIP intact. If you downloaded the APK on your phone, only copy the ZIP.
4. Allow room for two copies of the archive during import. A 3 GB ZIP needs about 6 GB free before transfer, plus space for the app and saves.

#### 3. Install and start the game

1. Open **Files → Downloads** on your phone and tap the APK.
2. If Android asks for permission, open **Settings**, allow this file manager to install apps from this source, then return and tap **Install**. You can turn the permission off again after installation.
3. Tap **Open**. On the first screen, tap **data.zip** and select **Downloads → data.zip**.
4. Wait while the counter increases. The game starts automatically after the import. Once you reach the main menu, you can delete the ZIP and APK from Downloads. Keep your original ZIP on your PC.

**Import failed?** Check free internal storage, confirm that you used **Store** and check for an extra folder such as `data/data/global/`. Correct the ZIP and tap **data.zip** again.

#### 4. Controls and updates

- [See the Android touch controls](#android-touch-controls-experimental). Connecting a gamepad hides the touch controls automatically.
- Use the same release, data type (Classic or Resurrected) and character mode. The host must stay online. A new or returning device can join a running game with one eligible character if there is a free seat and the replay history still fits. Guests keep loot, XP and gold. Their solo act, quests, waypoints and difficulty unlocks stay separate.
- When the app offers an update, tap **OK** to download it. Open the new APK from **Downloads** and choose **Update**. Tap **Cancel** to keep playing.
- **Keep the existing app installed.** Uninstalling or clearing app storage can erase your characters and imported data. Replacing the ZIP in Downloads after the first import does not change the app’s private copy.

#### Android troubleshooting

| Problem | What to check |
| --- | --- |
| Import fails | Free up internal storage. Check that the ZIP uses Store and contains files under both `data/global/` and `data/local/`. |
| Only simple map outlines appear | Include the [automap files](#original-automap-graphics) when preparing your ZIP. |
| Touch buttons are missing | Disconnect your gamepad or tap the small + if you hid the controls. |
| Cannot join a LAN game | Check the network, version, edition, character mode, difficulty and free seats. If the replay history is full, start a new session. |

### Linux Desktop (experimental)

Follow the [Linux setup guide](INSTALL-LINUX.md). Put the same data beside `Sanctuary Unbound.sh`.

**Legion Go on SteamOS** — Before launching, open the game's **Properties → Controller** in Steam and explicitly select **Enable Steam Input**. The default setting gave partial control in testing.

![Where to put loose data or data.zip on a handheld and Windows](install-layout.svg)

**Game cannot find its files?** Check for an extra directory. The correct path is `data/global/palette/act1/pal.dat`, including inside the ZIP. Avoid `data/data/global/`. On handheld, open `log.txt` in your [port folder](#portmaster-handheld).

### Raspberry Pi ARM64 (experimental)

Use the [Raspberry Pi ZIP for v0.604](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-v0.604-Raspberry-Pi-ARM64.zip) on 64-bit Raspberry Pi OS Desktop or 64-bit Batocera. Hardware testing is pending. Extract the package and read `START-HERE.txt`. You can reuse your [Resurrected data.zip](#optional-single-file-game-data). Leave that file zipped. Loose `data/global/` and `data/local/` folders also work beside the game binary.

**Raspberry Pi OS Desktop**

1. Extract the package into a writable folder under your home directory. Put `data.zip` in the extracted `ports/sanctuaryunboundpi/` folder.
2. Open a terminal in the extracted `ports/` folder. Run these commands one at a time.

```sh
sudo apt update
sudo apt install libsdl2-2.0-0 python3 python3-tk ca-certificates
chmod +x "Diablo II - Sanctuary Unbound Pi.sh" sanctuaryunboundpi/sanctuaryunbound-pi
sh "Diablo II - Sanctuary Unbound Pi.sh"
```

3. Use the launcher as your regular desktop user. It asks before downloading an update and installs it after the game closes. Offline play works. Back up `ports/sanctuaryunboundpi/save/` before updating.

**Batocera**

1. Copy both entries from the extracted `ports/` folder into `roms/ports/` on the Batocera share. The launcher and the `sanctuaryunboundpi/` folder should sit side by side.
2. Put `data.zip` in `roms/ports/sanctuaryunboundpi/`. Refresh the games list and launch **Diablo II - Sanctuary Unbound Pi** from Ports.
3. Updates are manual. Back up `/userdata/saves/ports/sanctuaryunboundpi/` first and keep your game data in place.

## Optional Steam shortcut and artwork

1. Open the Steam desktop client. Choose **Games → Add a Non-Steam Game to My Library**.
2. Choose **Browse**, select `Sanctuary Unbound.exe` on Windows or `Sanctuary Unbound.sh` on Linux, then choose **Add Selected Programs**. On Linux, [use the native launcher](INSTALL-LINUX.md) with Proton disabled.
3. In the Steam Library, open the shortcut's **Properties** if you want to rename it to **Sanctuary Unbound**. Keep the shortcut pointed at the Windows executable or Linux launcher in your permanent installation folder. [Steam Support instructions](https://help.steampowered.com/en/faqs/view/4B8B-9697-2338-40EC)
4. Use the images in **Steam Artwork**. In the Library grid, right-click the game tile and use **Manage → Set custom artwork**. Choose **Library Cover.png** for the tall cover or **Library Tile.png** for a wide tile.
5. On the game's Library page, right-click the header area and use the custom background and logo options. Choose **Library Background.png** and **Library Logo.png**.

The Steam entry launches your local copy. For updates, follow the instructions below.
## Updating an existing installation

Back up your complete save folder first. If your updater cannot find the release, extract the new download into your existing installation and update shortcuts. Keep `save/`, `data/`, `data.zip` and `recordings/`. Check characters and stash before deleting a backup.

For LAN issues include both host and guest logs, device names, build numbers and game data types.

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

**LAN** — Use the same release, data type (Classic or Resurrected) and character mode. The host must stay online. A new or returning device can join a running game with one eligible character if there is a free seat and the replay history still fits. Guests keep loot, XP and gold. Their solo act, quests, waypoints and difficulty unlocks stay separate.

**Local co-op** — Dynamic split-screen is the default. With multiple local players, the first active player on each device can choose **Settings → Map and Interface → Always Split**. Each device saves its own preference.

## Optional single-file game data

You can copy a single `data.zip` to your device instead of copying the exported folders separately. This avoids creating thousands of separate files on the SD card during setup. In one handheld comparison from the same SD card, measured loading took **5.31 seconds with the ZIP** and **6.66 seconds with loose files**, about **20% faster**. Both stayed around **60 FPS** once in play. Results may vary by device and card.

### Create data.zip with PowerShell on Windows

1. Finish [exporting the folders](#3-export-the-folders). In File Explorer, open the folder that directly contains `global` and `local`. Click the address bar and copy its full path.
2. Find `pack-game-data.ps1` in the extracted Windows release or [open the script on GitHub](https://github.com/RoesMeister/sanctuary-unbound/blob/main/tools/pack-game-data.ps1) and choose **Download raw file**.
3. Open the folder containing the script in File Explorer. Press **Alt+D**, type `powershell` in the address bar and press Enter. Run `dir .\pack-game-data.ps1` to check that PowerShell can see the file.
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

#### If Windows says "running scripts is disabled on this system"

**Only the optional ZIP packer uses a script.** For movies, skip straight to [Optional cinematics](#optional-cinematics). You can also use [manual packing](#manual-packing-and-optional-files) or copy the loose folders without changing any settings.

On your own PC, if you have checked the script from the release and trust it:

1. In the PowerShell window you opened in step 3, type `Get-ExecutionPolicy`. If it says `Restricted`, run `Set-ExecutionPolicy -Scope Process -ExecutionPolicy RemoteSigned` and confirm if prompted. This applies only to this window. Leave managed PC policies alone.
2. If Windows says the downloaded script is **not digitally signed**, right-click only `pack-game-data.ps1` in Explorer, choose **Properties → General → Unblock → Apply** if available. This unblocks that file permanently.
3. Run the pack command again in the same window. Check for `data.zip` in your output folder, then close PowerShell. If still blocked, use [manual packing](#manual-packing-and-optional-files).

[Microsoft's guide to PowerShell execution policies](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.core/about/about_execution_policies?view=powershell-5.1)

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

## Original automap graphics

If the map already shows blue rivers, paths and detailed walls, you can skip this step. Older exports may only show simple outlines. The port falls back to those outlines if the map table or main graphics file is missing.

![Detailed automap with the river, paths and waypoint in the Rogue Encampment](automap.png)

### Add the files alongside an existing data.zip

These steps apply to PortMaster, Windows and Linux Desktop. **Keep your existing `data.zip` in place.** You can add just the three files below without unpacking or rebuilding it.

1. Close the game. In your own Diablo II: Resurrected export, find `global/excel/automap.txt`, `global/ui/automap/maximap.dc6` and `global/ui/automap/maximaps.dc6`. If they are missing, use CASC Modern as described in steps 2 and 3 of this guide to export them from `data/global/`. Both DC6 files are needed for the two map sizes.
2. Open the folder containing `data.zip`. On PortMaster this is `ports/sanctuaryunbound/`. On Windows and Linux Desktop it is the game folder.
3. Open or create a folder named `data` **next to** `data.zip`. Copy the three files into the matching subfolders below. Create missing folders and keep the names lowercase. Merge with any existing folders so your other files stay in place.

```text
sanctuaryunbound/
  data.zip
  data/
    global/
      excel/
        automap.txt
      ui/
        automap/
          maximap.dc6
          maximaps.dc6
```

4. Start the game and check both the full map and the corner map in an explored area. If you still see only outlines, check for an extra `data/` folder. The table belongs in `data/global/excel/`, not `data/data/global/excel/`.

The game checks loose files first and reads the remaining files from the ZIP. Leave `save/` untouched. If you already use loose game data, add the same three files to your existing `data/` folder.

## Optional Warlock skill icons and panels

Export these two files from your own Resurrected installation. Place them under the same relative paths inside the port's `data/` folder.

- `hd/global/ui/spells/warlock/waskillicon.lowend.sprite`
- `hd/global/ui/spells/skill_trees/waskilltree.lowend.sprite`

The port uses fallback art when an optional file is missing.

## Optional cinematics

Use a Windows PC to combine the movie (`.webm`) and its soundtrack (`.flac`) into one playable `.mpg`. **You can do this in Command Prompt without enabling PowerShell scripts.** This example uses Act II.

### 1. Put three files in one folder

Create an empty folder, for example `C:\Games\Cutscenes`. In File Explorer, enable **View → Show → File name extensions**. Copy these files into it:

| File | Where to find it |
| --- | --- |
| `ffmpeg.exe` | Choose a Windows build from [FFmpeg downloads](https://ffmpeg.org/download.html), extract it and open its `bin` folder. |
| `act02start.webm` | Export `data/global/video/act2/act02start.webm` in CASC Modern. |
| `act02start.flac` | Export `data/local/video/act2/act02start.flac`. If missing, also check `data/hd/local/video/` and the language folders in CASC Modern. Choose the matching scene and spoken language. |

Copy the three files side by side. Leave the act folders in your original export.

![Matching WEBM and FLAC files go into FFmpeg. Only the resulting MPG goes into the loose video folder.](convert-video.svg)

### 2. Open a terminal in that folder

Click the **address bar** at the top of the folder showing those three files (or press **Alt+D**). Type `cmd` and press **Enter**. In the window that opens, type `dir /b` and press Enter. You should see all three names, in any order.

![Press Alt+D in the folder, enter cmd, then run dir /b to check the three files](cutscene-terminal.svg)

If any are missing, check the folder and spelling before continuing. You can also open `powershell` there and use `Get-ChildItem -Name` instead.

### 3. Convert for your device

Copy **one** command below, paste it into that window and press Enter. Wait until the prompt returns. Both commands use the same output name. Move the first result before making another version.

#### Handheld cutscenes

Export at 640×360 to reduce decoding work and file size on handhelds.

```powershell
.\ffmpeg.exe -i act02start.webm -i act02start.flac -map 0:v:0 -map 1:a:0 -vf "scale=640:360:force_original_aspect_ratio=decrease,pad=640:360:(ow-iw)/2:(oh-ih)/2" -r 24 -c:v mpeg1video -q:v 5 -c:a mp2 -b:a 128k -ac 2 -ar 44100 -f mpeg ".\act02start.mpg"
```

#### Desktop cutscenes

For Linux Desktop, try the same conversion on Windows and copy the result beside the Linux launcher under `data/global/video/`. Linux playback still needs testing.

Keep the source resolution. The Act II source tested with v0.500 was 1920×1080 at 24 fps. The Windows build decoded it with MP2 audio. This profile produces larger files than the handheld profile.

```powershell
.\ffmpeg.exe -i act02start.webm -i act02start.flac -map 0:v:0 -map 1:a:0 -r 24 -c:v mpeg1video -q:v 3 -maxrate 12M -bufsize 1792k -c:a mp2 -b:a 192k -ac 2 -ar 44100 -f mpeg ".\act02start.mpg"
```

### 4. Find the movie and check the sound

The last argument, `".\act02start.mpg"`, saves the movie **in the terminal's current folder**. In this example you now have a fourth file, **`C:\Games\Cutscenes\act02start.mpg`**. Run `explorer.exe .` (include the dot) to open that folder.

- Play the **MPG** on your PC. Check that you see the scene and hear the right language. The original WEBM may be silent.
- **No file?** Check the last error in the terminal. If it says “No such file or directory”, check both input names and extensions against step 1.
- **Prefer another output folder?** Create it first. Replace only the final quoted filename with a full path, for example `"C:\Games\My Videos\act02start.mpg"`. Keep the quotes around paths with spaces.

### 5. Copy the finished movie

Create missing folders and copy only the MPG. Keep it outside `data.zip` even if you packed the rest of the game.

| Device | Final location |
| --- | --- |
| PortMaster | `ports/sanctuaryunbound/data/global/video/act02start.mpg` on your games card |
| Windows or Linux | `data/global/video/act02start.mpg` inside the folder containing the game launcher |

![Copy the finished MPG beside the other movies in the loose video folder on the card](cutscene-copy.svg)

### 6. Repeat for the other movies

The first two columns show example paths **relative to** `data/global/video/` for video and `data/local/video/` for sound. Copy each pair into your working folder. In the command, replace `act02start` in all three places with the new name. For example, use `d2intro.webm`, `d2intro.flac` and `d2intro.mpg` for the opening movie.

| Video source | Sound source | Finished file in `data/global/video/` |
| --- | --- | --- |
| `d2intro.webm` | `d2intro.flac` | `d2intro.mpg` |
| `act2/act02start.webm` | `act2/act02start.flac` | `act02start.mpg` |
| `act3/act03start.webm` | `act3/act03start.flac` | `act03start.mpg` |
| `act4/act04start.webm` | `act4/act04start.flac` | `act04start.mpg` |
| `act4/act04end.webm` | `act4/act04end.flac` | `act04end.mpg` |
| `d2x_intro.webm` | `d2x_intro.flac` | `d2x_intro.mpg` |
| `act5/d2x_out.webm` | `act5/d2x_out.flac` | `d2x_out.mpg` |

Keep the finished filenames lowercase. All seven MPG files go directly into the same `video/` folder. If a movie plays on your PC but the game skips it, check for an extra act folder or a double extension such as `.mpg.mpg`.

**Playback on handhelds:** Leave `ffmpeg.exe` on your PC. You only need a separate handheld FFmpeg for gameplay recording.

## Optional gameplay recording

Screenshots and ordinary gameplay work without FFmpeg. MP4 recording uses FFmpeg to encode video and game audio.

- **Windows.** Follow the Windows build links on the [official FFmpeg download page](https://ffmpeg.org/download.html). Choose a build with H.264 (libx264) and AAC support. Extract the archive and copy `bin/ffmpeg.exe` next to `Sanctuary Unbound.exe`. No system-wide install or PATH change is needed when you launch the game from that folder.
- **Linux Desktop (experimental).** Install FFmpeg with libx264 and AAC support through your distribution or place an executable `ffmpeg` beside `d2port`. See the [Linux guide](INSTALL-LINUX.md).
- **PortMaster.** Use a compatible ARM64 `ffmpeg` supplied by your firmware or place one next to the port binary.

In the pause menu, choose **Record Gameplay**, return to the game, and then choose **Stop Recording**. Wait for the save confirmation and open the `recordings/` folder next to the port executable. If the Windows build reports that it cannot save the MP4, first check that `ffmpeg.exe` is next to the game executable.

## First launch and controls

Select a saved character or choose the campfire to create one. On the class selection screen, use left and right to change class and up and down to switch between Softcore and Hardcore.

Open **Controls** to check your assigned buttons. The diagrams below show the default positions. If you have one stick or no sticks, choose the corresponding layout under **Button Mapping**.

| Xbox (desktop default) | Nintendo (PortMaster default) | PlayStation |
| --- | --- | --- |
| [![Xbox controller with B for interact](controller-layout.png)](controller-layout.png) | [![Nintendo controller with A for interact](controller-nintendo.png)](controller-nintendo.png) | [![PlayStation controller with Circle for interact](controller-playstation.png)](controller-playstation.png) |

Select a diagram to see it at full size. The right button confirms and the bottom button goes back on all three layouts.

### Android touch controls (experimental)

Tap a skill, then **+ Learn** to spend a point. Use the red **+** beside an attribute to raise it. Menu controls change with the active panel. Connect a controller to use the controller layout.

This is the first version of the Android touch layout. Button placement and size may change based on your feedback. Connect a controller to hide the touch controls automatically.

![Android touch controls with labelled buttons](android-controls.png)

In menus, the movement stick becomes a D-pad. With the default layout, tap the right button to confirm or the bottom button to go back. Tap a red **+** when you level up to spend attribute or skill points.

### Default face buttons

Use the physical position to find an action when switching controllers. Custom mappings can change these defaults.

| Position | Xbox | Nintendo | PlayStation | Action |
| --- | --- | --- | --- | --- |
| Right | B | A | ○ Circle | Confirm, interact or use Skill 1 |
| Bottom | A | B | ✕ Cross | Back or Skill 2 |
| Left | X | Y | □ Square | Swap, sell or use Skill 3 |
| Top | Y | X | △ Triangle | Cycle panels or use Skill 4 |

### Keyboard controls (experimental)

You can play solo or share one keyboard between two players in local co-op. Keyboard controls are still experimental.

Open **Controls → Keyboard** to view or change the bindings for each player.

![Keyboard settings for Player 1 with the default WASD layout](keyboard-layout.png)

In the local co-op lobby, press **Enter** for the WASD layout. When the next player slot is ready, press **Right Ctrl** or **numpad Enter** for the arrow-key layout. Each layout can be assigned to one player at a time.

| Default controls | WASD layout | Arrow-key layout |
| --- | --- | --- |
| Move | W, A, S, D | Arrow keys |
| Walk/run | Left Shift | Right Shift |
| Skills 1–4 | Space, E, R, F | Right Ctrl, J, L, O (letter) |
| Inventory | I | P |
| Skill tree | T | U |
| Character stats | G | H |
| Back | Backspace | Delete |

### Character statistics and Hardcore

On the single-player **Choose Character** screen, highlight a save and press the top face button for **Stats**. Use left and right to check attributes, lifetime records and death history. In game, compare your base attributes with equipment bonuses and check the four skills in your active set.

![Choose Character with a saved Barbarian highlighted and the Stats shortcut at the bottom](character-select.png)

**Hardcore death is permanent.** Check the confirmation before starting. Selecting a fallen hero opens their memorial. Hardcore and regular characters have separate shared stashes.

The game automatically saves a Hardcore memorial in `screenshots/memorials/` when the character dies. Back up this folder along with `save/` to keep the death image when moving to another device.

To share a card, open **Stats → Export PNG** from character selection. The PNG goes in `screenshots/profiles/`. You can inspect gear on both living and fallen heroes. [Compare the three example cards](https://github.com/RoesMeister/sanctuary-unbound/blob/main/docs/screenshots/README.md#shareable-character-cards).

### Crafting guides

Both guides are available in single-player.

- **Horadric Cube Guide** — Once you have the Cube, open it and select the guide. Pick a recipe, review the ingredients and confirm the transfer. In town you can draw from your stash. Outside town you can only use the Cube and inventory. Return to the Cube and press **Transmute** to craft.
- **Runeword Encyclopedia** — Open the guide from your stash. Check the required base type, exact socket count and rune order. Transfer the runes to your inventory, then insert them into the non-magical socketed item in the listed order. Runewords do not use the Cube.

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
