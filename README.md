# Switch NX Multi Cod Mod Loader

A Nintendo Switch homebrew app by **SwitchBrew** that manages mods for several Call of Duty Switch ports from one place. Pick a game, pick a mod, press **A**, then start the game.

> **Beta.** The loader and some of the game ports it supports are still in development. Not every mod will load.

---

## Supported games

| Tile | Modes | Mod format | What the loader does |
|---|---|---|---|
| **Modern Warfare 2** (mw2nx) | one list | script mod **folders** | Sets `mw2mp_mod = "name"` in `mw2mp.toml` |
| **Black Ops 2** (BO2-Requiem-NX) | Multiplayer, Zombies | `.gsc` files | Copies the mod into the game's `scripts\mp` or `scripts\zm` |
| **Call Of Duty Black Ops** (OpenBLOPS-NX) | Multiplayer, Zombies | `.gsc` files | Copies the mod into the game's `scripts\mp` or `scripts\zm` |
| **Call of Duty 4** | none | | Not supported yet (the tile only shows a notice) |

You need your own working install of each game port. This app only manages the mods.

---

## Install

1. Download **Switch NX Multi Cod Mod Loader.nro**
2. Copy it to the /switch/ Folder on your SD card.
3. Open it from the homebrew menu.

On first run the app creates its data folder, /switch/Switch NX Multi Cod Mod Loader/

---

## Using the app

### Home screen

| Control | Action |
|---|---|
| **Left / Right** | Move between game tiles |
| **A** | Open the selected tile |
| **Down / Up** | Move between the tiles and the bottom buttons |
| **A** on a button | Power Off, Restart or Settings |
| **Y** | Open Settings |
| **B** or **+** | Exit |
| Touchscreen | Tap a tile or button |

### Notices

Some games show a **Please Note\*** box before they open:

- **Black Ops 2:** some GSC files may need porting to work on this version.
- **Call Of Duty Black Ops:** the loader and the game are in beta, and not all GSC mods may load.
- **Call of Duty 4:** the game is not supported yet.

Press **A** to continue, or **B** to go back.

### Mod lists

| Control | Action |
|---|---|
| **Up / Down** | Choose a mod |
| **A** | Enable it (or **No mod** to turn mods off) |
| **B** | Back |
| **+** | Exit |

The mod that is active is tagged **Active**, and the side panel shows its name. Always **close the game before changing mods**.

---

## Adding mods

### Modern Warfare 2

1. Put each mod in its own folder here:

   ```
   sdmc:/atmosphere/contents/01F2D6C0A9E40000/mods/<mod name>/
   ```
2. Open the **Modern Warfare 2** tile, pick the mod and press **A**.

The loader writes the mod's folder name into `mw2mp.toml` (in `01F2D6C0A9E40000`), keeps the rest of the file as it is, and creates it if it is missing. **No mod** clears the setting.

### Black Ops 2 and Black Ops (GSC mods)

1. Put your `.gsc` mods in the app's library folder for that game and mode:

   | Game | Multiplayer | Zombies |
   |---|---|---|
   | Black Ops 2 | `bo2\mp\` | `bo2\zm\` |
   | Black Ops | `bo1\mp\` | `bo1\zm\` |

   These are inside `/switch/Switch NX Multi Cod Mod Loader/`.
2. A mod can be a **single `.gsc` file**, or a **folder of `.gsc` files**. Folders appear in the list as one entry, and every `.gsc` file directly inside is copied. Subfolders and other file types are ignored (up to 64 files per folder).
3. Open the game tile, choose **Multiplayer** or **Zombies**, pick the mod and press **A**.

The loader copies the files into the game's scripts folder:

| Game | Scripts folder |
|---|---|
| Black Ops 2 | `/switch/t6game/scripts/mp` and `/zm` |
| Black Ops | `/switch/OpenBLOPS-NX/scripts/mp` and `/zm` |

How it behaves:

- **One mod at a time.** Choosing a mod removes the previously installed one. **No mod** removes them all.
- **Your own files are safe.** It only deletes files that match its library copies, never scripts you placed by hand.
- **Name clashes.** If a different file with the same name is already in the scripts folder, the loader stops and tells you instead of overwriting it.
- Files are copied flat into the scripts folder, so mods that need their own subfolders will not work this way.

---

## Settings

Open Settings from the home screen. **Up/Down** picks a row, **Left/Right** (or **A**) changes it, **B** goes back. Changes save automatically.

| Setting | Options |
|---|---|
| **Accent colour** | Blue, Green, Purple, Orange, Red, Teal, Yellow, Pink, Rainbow (cycles through colours) |
| **Background dimming** | 0% to 80%, in steps of 10. The darkening layer over your background image |
| **Loading bar** | On or Off. Off makes mods switch instantly |
| **Background** | **None** or any image found in the app folder |

---

## Customising

Everything below goes in `/switch/Switch NX Multi Cod Mod Loader/` on the SD card. All images are optional.

| What | File | Size |
|---|---|---|
| Start-up splash screen | `splash.png` or `splash.jpg` | 1280 × 720 |
| Backgrounds | any `.png`, `.jpg` or `.jpeg` in the folder | 1280 × 720 |
| Tile icons | `icons\<name>.png` | 128 × 128 |

- **Splash screen:** shown for about 2.5 seconds on launch with a loading bar along the bottom, so keep the bottom strip of the image fairly clear. Without an image you get a plain screen with the app name. Note that `splash.png` also shows up in the background list.
- **Backgrounds:** pick one in Settings. Other sizes are stretched to fill the screen, so keep them 16:9. Files over about 2 MB slow start-up slightly.
- **Tile icons** (without them, a tile shows short text instead):

  | File | Tile |
  |---|---|
  | `mw2.png` | Modern Warfare 2 |
  | `bo2.png`, `bo2_mp.png`, `bo2_zm.png` | Black Ops 2, and its Multiplayer and Zombies tiles |
  | `cod4.png` | Call of Duty 4 |
  | `bo1.png`, `bo1_mp.png`, `bo1_zm.png` | Black Ops, and its Multiplayer and Zombies tiles |

Images are read when the app starts, so reopen it after adding or changing them.

### Folder layout

```
/switch/
├── Switch NX Multi Cod Mod Loader.nro
└── Switch NX Multi Cod Mod Loader/
    ├── settings.txt            (saved settings, made by the app)
    ├── splash.png              (optional)
    ├── my-background.png       (optional, any name)
    ├── icons/                  (optional tile icons)
    ├── bo2/
    │   ├── mp/                 (your Black Ops 2 Multiplayer .gsc mods)
    │   └── zm/                 (your Black Ops 2 Zombies .gsc mods)
    └── bo1/
        ├── mp/                 (your Black Ops Multiplayer .gsc mods)
        └── zm/                 (your Black Ops Zombies .gsc mods)
```
## Notes

- This is an unofficial community tool. It is not affiliated with or endorsed by Activision or Nintendo.
- You need legally obtained copies of the games. No game files or mods are included.
- Mods are made by other people and can crash a game. Back up anything you care about.
- Please keep mods that give an unfair advantage to private or offline matches with players who agree to them.

### Game ports this works with

- Modern Warfare 2: [kyokoxdev/mw2nx](https://github.com/kyokoxdev/mw2nx)
- Black Ops 2: [HDErick/BO2-Requiem-NX](https://github.com/HDErick/BO2-Requiem-NX)
- Black Ops: [HDErick/OpenBLOPS-NX](https://github.com/HDErick/OpenBLOPS-NX)

Made by **SwitchBrew**.
