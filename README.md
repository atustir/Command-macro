# CommandMacro

A native mod for **Minecraft Bedrock (Android)** running in **LeviLauncher**.
Hold **Alt** (configurable) and press a key to send a chat command. Up to 50 macro slots,
with a draggable in-game editor.

## Install
1. Download `CommandMacro.levipack` from the [Releases](../../releases) page
   (or from the latest workflow run under **Actions → Artifacts**).
2. In LeviLauncher, open the mod manager and import the `.levipack`, then enable it.
3. Launch Minecraft through LeviLauncher.

## Requirements
- Android 9+, 64-bit ARM (`arm64-v8a`)
- LeviLauncher
- **Minecraft Bedrock 1.26.66 (arm64)**. Command sending is locked to that exact build
  (see `src/mod/GameOffsets.h`). On any other build the mod hooks nothing, the game is left
  untouched, and macros are not sent. The overlay and config still load.

## Build it yourself
GitHub Actions builds it for you on every push (see `.github/workflows/build.yml`). To build locally you need
the Android NDK r28c, [xmake](https://xmake.io) and Python 3:

```
xmake f -y -p android -a arm64-v8a -m release --ndk=/path/to/android-ndk-r28c
xmake -y
```

Output: `dist/CommandMacro.levipack`

## Project layout
| Path | What it is |
|---|---|
| `src/` | C++ source of the mod |
| `manifest.json` | LeviLauncher manifest (`preload-native`, entry `libCommandMacro.so`) |
| `xmake.lua` | Build script (fetches the preloader SDK automatically) |
| `scripts/package_levipack.py` | Zips `manifest.json` + `libCommandMacro.so` into a `.levipack` |
| `scripts/embed_font.py` | Embeds the overlay font into the library |
| `docs/DEVELOPER_NOTES.md` | Original design/API notes |

## Credits
- Locations of the game functions used for command sending come from the work of the
  **Uranium Client** author (Minecraft 1.26.66).
- Overlay font: IBM Plex Mono, © IBM Corp., SIL Open Font License 1.1 (`resources/OFL.txt`).
- Built for [LeviLauncher](https://github.com/LiteLDev/LeviLaunchroid).

## Disclaimer
Do not use this to violate Mojang/Microsoft's user agreements or any server's rules.
Use at your own risk; the authors are not responsible for bans or other issues.
