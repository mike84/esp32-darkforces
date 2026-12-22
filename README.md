# Dark Forces for ESP32-S3

Run the DOS game data with the ESP32 adaptation of The Force Engine. This single-player build includes physical controls, I²S effects and music, and playback of the original LFD scenes.

**Bring your own game files.** This repository contains the port and preparation tools. It downloads pinned engine sources and board support when you prepare the project. No launcher, ROMs, game archives or prebuilt images are included.

## 1. Choose the hardware

Use an ESP32-S3 N16R8 with 16 MiB QIO flash, 8 MiB octal PSRAM, a landscape 320 × 240 ILI9341 and a FAT32 microSD card. See the [wiring table, button order and pin overrides](https://github.com/mike84/esp32-arcade-platform/tree/2a8aa0717eb95d573542c16a35d4150366a2a5af#hardware) before connecting your hardware.

| Board option | Display and storage | Controls and sound |
| --- | --- | --- |
| `freenove` | FNK0104 onboard LCD and one-bit SDMMC | External MCP23017 at 0x20, onboard ES8311 |
| `generic` | SPI LCD and separate one-bit SDMMC | Eleven active-low GPIO switches and I²S amplifier |

The generic example uses LCD MOSI/CLK/CS/DC/BL on 11/12/10/13/21, SD CLK/CMD/D0 on 38/40/39, and I²S BCLK/WS/DOUT on 5/7/8. Each switch connects to ground. A shared SPI card reader needs a different driver. Check your board for reserved pins.

## 2. Prepare the project

Use Git and [ESP-IDF 5.3.5](https://github.com/espressif/esp-idf/releases/tag/v5.3.5) with its ESP32-S3 tools, CMake, Ninja and Python 3.11. Open an ESP-IDF PowerShell terminal in a short path without spaces. Run all commands in the same session. The first preparation needs internet access.

```powershell
git clone https://github.com/mike84/esp32-darkforces.git
cd esp32-darkforces
$env:IDF_COMPONENT_MANAGER = "0"
$env:PYTHONUTF8 = "1"
python -X utf8 prepare.py --board freenove
```

For direct GPIO, replace `--board freenove` with `--board generic`. Append `--pins my-pins.json` for local overrides. The generated project lives under `build/app`. Repeat preparation after changing pins or source. Keep edits in this repository’s source files. Generated files may be overwritten.

## 3. Prepare the card

Make a ZIP of the DOS installation with `DARK.GOB`, `SPRITES.GOB`, `SOUNDS.GOB`, `TEXTURES.GOB` and the complete `LFD/` folder including `AGENTMNU.LFD`. The files can be inside a parent directory. Use the original DOS data layout.

```powershell
python -X utf8 pack.py "C:/Games/dark-forces.zip"
```

Copy the **contents** of **build/df/data/** to **/roms/df/** on the card. Check for `/roms/df/DARK.GOB` and `/roms/df/LFD/AGENTMNU.LFD`. Keep the card writable for `DARKPILO.CFG` and preserve that file when updating.

## 4. Build and run

```powershell
idf.py -C "build/app" -D IDF_TARGET=esp32s3 build
```

**Flashing replaces the bootloader, partition table and app.** Use a dedicated board or back up the existing installation first. This is a single-game factory layout. Keep it off an existing multigame cabinet. Insert the prepared card with power off, connect USB, replace COM7 with your port and run the following.

```powershell
idf.py -C "build/app" -p COM7 flash monitor
```

Press Ctrl+] to close the monitor. If the game restarts at boot, check the card format, data paths, SD pull-ups and PSRAM detection. For a blank screen, verify backlight enable and D/C, then try `{"spi_hz": 20000000}` as a pin override. A revision mismatch means the dependency cache is stale. Move the reported checkout aside and prepare again.

## 5. Play

Watch the intro or press B to skip. Press L on the agent screen to create an agent. Press Start to accept the default name, again to begin, and again to accept the briefing. Allow several seconds for the first level. For a custom name, hold Reset and use Right to add a letter, Up or Down to change it, and Left to delete.

| Input | Action |
| --- | --- |
| Stick | Move and turn, or move menu cursor |
| A / B | Jump / fire, click / cancel in menus |
| L / R | Strafe |
| Start / hold Start | Use a switch or door / menu |
| Reset tap | Next weapon |
| Reset + B / A | Alternate fire / headlamp |
| Reset + Up / Down | Map / crouch |
| Reset + Start / hold both | Gas mask / night vision when available |

Release the other button before releasing Reset.

Volume cycles through off, low, normal and high. Hold the game Reset button alone for three seconds to reboot. Unsaved progress will be lost.

## Verification and credits

Both profiles were cross-compiled for ESP32-S3 on Windows. The standalone images have not been play-tested on hardware. See [source credits and usage terms](NOTICE.md) and the [dependency lock](https://github.com/mike84/esp32-arcade-platform/blob/2a8aa0717eb95d573542c16a35d4150366a2a5af/sources.json). Keep your game files and generated outputs private.
