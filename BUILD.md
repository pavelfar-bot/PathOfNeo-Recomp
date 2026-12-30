# Build & localization / Сборка и перевод

[English](https://github.com/pavelfar-bot/PathOfNeo-Recomp#first-launch) · [Русский](https://github.com/pavelfar-bot/PathOfNeo-Recomp/blob/main/README.ru.md)

## Windows x64

The release ZIP already includes the tools for first launch. To rebuild the host executable, install Git, Visual Studio 2022 with Desktop development with C++, Windows SDK, CMake 3.25+, Ninja and LLVM (Clang and LLD). Use an extracted original Xbox USA disc at `assets/default.xbe`. Run these commands from the repository root. The first build fetches dependencies.

В готовом ZIP уже есть инструменты для первого запуска. Для пересборки самой программы установите Git, Visual Studio 2022 с компонентами C++ для настольных приложений, Windows SDK, CMake 3.25+, Ninja и LLVM с Clang и LLD. Распакуйте американскую Xbox-версию в `assets`. Выполните команды из корня репозитория. При первой сборке потребуются сетевые зависимости.

```powershell
git clone https://github.com/TGP482/XboxXBERecomp.git sdk
git -C sdk checkout dcb0e4ec3e445038c16712777864654a9172f791
git -C sdk apply --check ../path-of-neo.patch
git -C sdk apply ../path-of-neo.patch
.\build.bat
```

Output / Результат — `out/build/release/TheMatrixPON.exe`. Keep your game files and generated code local. Не публикуйте ресурсы, скомпилированный код игры и рабочую папку компилятора.

### DLSS

The host can be built with the [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS/tree/9981c6350dc58c0ce21f024fd65e31e851c31689) under `tools/ngx` before configuring. For the prebuilt release, DLSS requires a compatible RTX GPU, DirectX 12 and the SDK's `lib/Windows_x86_64/rel/nvngx_dlss.dll` beside the executable. The NVIDIA DLL is optional and supplied separately.

Для сборки с DLSS поместите SDK NVIDIA по ссылке выше в `tools/ngx` до запуска CMake. В готовом релизе для DLSS нужны RTX, DirectX 12 и файл `lib/Windows_x86_64/rel/nvngx_dlss.dll` из SDK рядом с EXE. Эта необязательная библиотека поставляется отдельно.

## Russian text

Use your own Russian PC edition by Akella and a single USA Xbox ISO in `assets`. No extraction is needed. An existing `assets/wad1.dfu` takes priority. Run the scripts from the folder containing `assets` and `localization` with Python 3.12 and Arial Bold installed. Replace the example path with your installation.

Для импорта русского текста нужны ваша русская ПК-версия «Акеллы», один ISO-образ Xbox (USA) в папке `assets`, Python 3.12 и Arial Bold. Распаковывать ISO не нужно. Если в папке уже есть `wad1.dfu`, скрипты используют его. Откройте PowerShell в папке с `assets` и `localization`. Вместо примера укажите путь к своей ПК-версии.

```powershell
py -3.12 -m pip install numpy Pillow
py -3.12 -X utf8 localization/import_akella.py "D:\Games\The Matrix - Path of Neo"
py -3.12 -X utf8 localization/build_ru.py
```

Select Russian in the launcher. The scripts create `localization/akella.json` and `assets/wad1.ru.dfu` locally. Keep both files private. The original `wad1.dfu` stays intact.

Выберите русский язык игры в лаунчере. Скрипты создают локальные файлы `localization/akella.json` и `assets/wad1.ru.dfu`. Не публикуйте эти файлы. Оригинальный `wad1.dfu` останется без изменений.
