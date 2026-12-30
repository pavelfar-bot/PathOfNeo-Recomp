# The Matrix: Path of Neo · Recomp

**Windows x64** · **v0.9.1** · DirectX 12 / Vulkan  
[Download for Windows](https://github.com/pavelfar-bot/PathOfNeo-Recomp/releases/download/v0.9.1/PathOfNeo-Recomp-v0.9.1-Windows-x64.zip) · [Русская инструкция](README.ru.md) · [Website](https://pavelfar-bot.github.io/PathOfNeo-Recomp/) · [Releases](https://github.com/pavelfar-bot/PathOfNeo-Recomp/releases)

An unofficial Windows port of the original Xbox edition, built with [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp). The first launch translates the executable from your own copy of the game into a Windows DLL.

> [!IMPORTANT]
> You need the **original Xbox USA edition** (title ID `4947007C`). The download contains the launcher, runtime and compiler. Game data, translated dialogue, saves and precompiled game code are excluded. The PC version cannot replace the Xbox files.

## First launch

1. Download **[PathOfNeo-Recomp-v0.9.1-Windows-x64.zip](https://github.com/pavelfar-bot/PathOfNeo-Recomp/releases/download/v0.9.1/PathOfNeo-Recomp-v0.9.1-Windows-x64.zip)** from Releases. GitHub's “Source code” archives are for developers.
2. Extract the entire ZIP into a writable folder. Keep the **compiler** folder beside **TheMatrixPON.exe**. Allow at least 1 GB of additional free space for compilation.
3. Create an `assets` folder next to `TheMatrixPON.exe` and copy your **original Xbox USA ISO** directly into it. **No need to extract or mount the ISO.** Any filename ending in `.iso` works.
4. Run **TheMatrixPON.exe**, switch the launcher to English using **RU / EN**, select the game language and press **Play**. Wait for compilation, then choose **Start**. Keep the compiler for updates.
5. The next launch reuses the locally built DLL. For updates, close the game and merge the new release into this folder. Keep your own `assets`, `hdd` and `settings.toml`.

```text
TheMatrixPON.exe
compiler/
assets/
  Path of Neo (USA).iso
```

### Akella Russian text without extracting the ISO

Keep one USA Xbox ISO in `assets` next to `TheMatrixPON.exe`. If you already have your own `wad1.ru.dfu`, put it beside the ISO and select Russian as the game language in the launcher.

To create the file from your Russian Akella PC edition, [download the import tools](https://github.com/pavelfar-bot/PathOfNeo-Recomp/releases/download/v0.9.1/PON-ISO-RU-Tools.zip) and extract **only the tools ZIP** beside `TheMatrixPON.exe`. The `localization` and `assets` folders should be side by side. With Python 3.12 and Arial Bold installed, open PowerShell in that folder and run the following commands. Replace the example path with your PC installation folder.

```powershell
py -3.12 -m pip install numpy Pillow
py -3.12 -X utf8 localization/import_akella.py "D:\Games\The Matrix - Path of Neo"
py -3.12 -X utf8 localization/build_ru.py
```

Select Russian as the game language in the launcher. The tools create `assets/wad1.ru.dfu` locally for menus and subtitles. The ISO and original voices stay unchanged.

## What's included

![Graphics settings in the v0.9.1 launcher](docs/launcher-en.png)

- Switch between DirectX 12 and Vulkan, select up to 4K, adjust sharpness and use AMD FSR 1. DLSS Quality and geometry motion vectors are available on compatible RTX systems with DirectX 12 and the [optional NVIDIA DLL](BUILD.md#dlss).
- Native-resolution text and button icons, widescreen combat HUD and fixes for lighting and SFD video playback.
- Remappable keyboard and mouse controls with automatic gamepad prompts. **WASD** moves, **Space** confirms or jumps, **Esc** opens Start, **F10** opens port settings.
- English and Russian launcher. [Import Russian text locally](BUILD.md#russian-text) from your own Russian PC edition. Voice acting stays unchanged.

## Help

**Compiler folder missing** — extract the whole release, including `compiler/config`, `compiler/include` and `compiler/xdk`. If compilation fails, check `logs/compile.log`.  
**Game not found** — make sure the `.iso` file is directly inside `assets`. For an already extracted game, check `assets/default.xbe`. Tested XBE SHA-1 is `42f74a7eae9897f42532584db5de9a8ef3567196`.  
**Steam Deck** — experimental. Set FSR in the launcher before starting under Proton. The 1280×800 tests ran on Windows. Some DLSS effects can still leave trails.

[Report a bug](https://github.com/pavelfar-bot/PathOfNeo-Recomp/issues/new) with your GPU, renderer, resolution, level and steps to reproduce. Remove personal paths from logs. Keep game files, DLLs and memory dumps private.

[Build instructions](BUILD.md) · [SDK license](LICENSE-SDK) · [Third-party notices](THIRD_PARTY.txt)

Independent fan project. All game names and trademarks belong to their respective owners.

