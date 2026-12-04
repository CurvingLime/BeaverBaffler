# Developer setup

How to get a computer ready to build the firmware and put it on the board.

The project builds with the **Arduino CLI** and the **STM32duino** core. This page is the command-line reference, and it's also what the automatic build check (CI) uses.

**Just want to click buttons?** Use the step-by-step [Arduino IDE guide](arduino-ide.md) instead.

## 1. Install tools

**macOS (Homebrew):**

```bash
brew install arduino-cli
```

**Windows:** `winget install ArduinoSA.CLI`, or download from <https://arduino.github.io/arduino-cli/latest/installation/>.

**Linux:** follow the install script at the link above.

**STM32 flashing tools (required to upload):** install **STM32CubeCLT** from ST
(<https://www.st.com/en/development-tools/stm32cubeclt.html>). It provides `STM32_Programmer_CLI`, which the STM32duino core uses for both DFU (USB) and SWD uploads. Make sure it is on your `PATH`:

```bash
STM32_Programmer_CLI --version
```

## 2. Install the board core and libraries

```bash
arduino-cli config init   # only the first time
arduino-cli config add board_manager.additional_urls \
  https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json
arduino-cli core update-index
arduino-cli core install STMicroelectronics:stm32      # needs version 2.9.0 or newer

arduino-cli lib install "Blues Wireless Notecard"      # note-arduino
arduino-cli lib install "OneWire"
arduino-cli lib install "DallasTemperature"
arduino-cli lib install "STM32duino Low Power"         # deep sleep (also installs STM32duino RTC)
```

Check it:

```bash
arduino-cli core list          # STMicroelectronics:stm32 >= 2.9.0
arduino-cli lib list           # Blues Wireless Notecard, OneWire, DallasTemperature, STM32duino Low Power, STM32duino RTC
```

### Using Arduino IDE 2 instead

See [arduino-ide.md](arduino-ide.md). It covers the same setup, plus uploading and the Serial Monitor, step by step.

## 3. Make your config file

Copy the example config and fill it in:

```bash
cp firmware/beaver_baffler/config.example.h firmware/beaver_baffler/config.h
```

`config.h` is in `.gitignore` and must never be committed.

The defaults in `config.example.h` are the settings for the dam. For bench testing, use the bench values below, so the serial monitor keeps working and data shows up within minutes.

| Setting | Meaning |
| --- | --- |
| `PRODUCT_UID` | From notehub.io → your project, e.g. `com.gmail.someone:beaverbaffler`. See [notehub.md](notehub.md) |
| `ALERT_LEVEL_CM` | Level above the crest that triggers an alert (agree it with the city) |
| `ALERT_RESET_CM` | How far the water must drop below `ALERT_LEVEL_CM` before another alert can go out. Default `5` |
| `SAMPLE_INTERVAL_MIN` | How often to measure. Default `15` (use `1` on the bench) |
| `SYNC_INTERVAL_MIN` | How often the Notecard uploads saved readings. Default `60` (use `5` on the bench) |
| `INBOUND_SYNC_MIN` | How often the Notecard checks for messages from the cloud. Default `720` |
| `USE_PERIODIC_SYNC` | `false` = `continuous` mode (bench), `true` = `periodic` mode (field). Default `true` |
| `USE_DEEP_SLEEP` | `true` = the STM32 deep-sleeps between readings (field). The serial monitor stops after the first reading. `false` = stay awake (bench). Default `true` |
| `POWER_OFF_SENSORS` | `true` = switch the sensors' power (`3V3_OUT`) off between readings. Default `true` |
| `BATTERY_CONNECTED` | `true` if the LiPo is in the JST jack. `false` on USB only, so no fake battery voltage is sent |
| `SHOW_NOTECARD_TRAFFIC` | `true` prints every Notecard request and response to the serial monitor |

See [software.md](software.md#timing) for why these timings were picked.

## 4. Build

**Board FQBN** (used by every command):

```bash
export FQBN="STMicroelectronics:stm32:Blues:pnum=CYGNET,usb=CDCgen,upload_method=dfuMethod"
# Using an STLINK-V3MINI instead? Use upload_method=swdMethod
```

Compile only (no hardware needed):

```bash
arduino-cli compile --fqbn "$FQBN" firmware/beaver_baffler
```

## 5. Flash over USB-C (DFU)

1. Set the **DIP switch next to the CX's USB-C port to `HST`**. In the `NC` position, USB goes to the Notecard instead of the STM32, and no DFU device appears.
2. Unplug the solar panel and connect USB-C to the computer.
3. Enter the bootloader: **hold `BOOT`, press and release `RST`, release `BOOT`**. Repeat this before every upload.
4. Upload:

```bash
arduino-cli upload --fqbn "$FQBN" firmware/beaver_baffler
```

If the CLI asks for a port, run `arduino-cli board list` and add `-p <port>`.

### No STM32CubeCLT? Use `dfu-util` instead

`dfu-util` is free, needs no ST account, and works for DFU uploads (`brew install dfu-util` on macOS). Build to a folder, then flash the `.bin`:

```bash
arduino-cli compile --fqbn "$FQBN" --output-dir build/beaver_baffler firmware/beaver_baffler
dfu-util -l          # should list "Found DFU: [0483:df11]". If not, redo BOOT + RST
dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D build/beaver_baffler/beaver_baffler.ino.bin
```

`dfu-util` sometimes hangs at the very end, after the board has already restarted into the new program. If the board shows up as a new `/dev/cu.usbmodem*` port, the upload worked, and you can stop `dfu-util` with Ctrl+C.

**Tip:** if `ls /dev/cu.usbmodem*` shows `usbmodemNOTE1`, the DIP switch is on `NC`. If it shows `usbmodemCYGN1`, the switch is on `HST`, but the board is still running its program, not the bootloader.

## 6. Serial monitor (debug output)

After upload, press `RST`. Then:

```bash
arduino-cli board list                                  # find the port, e.g. /dev/cu.usbmodem*
arduino-cli monitor -p <port> -c baudrate=115200
```

With `USE_DEEP_SLEEP true`, the port disappears when the board goes to sleep after its first reading. That's normal. Uploading still works, because `BOOT` + `RST` starts the bootloader whether the program is asleep or not.

## 7. Talking to the Notecard directly (optional)

Flip the DIP switch to `NC` and USB-C connects to the Notecard instead. Use the in-browser terminal at <https://dev.blues.io/terminal> to send JSON requests like `{"req":"card.version"}`. Flip it back to `HST` to flash the STM32.

## 8. Automatic build check (CI)

`.github/workflows/build.yml` compiles the firmware on every push, so a broken build shows up on GitHub right away:

```yaml
name: build
on: [push, pull_request]
jobs:
  compile:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: arduino/setup-arduino-cli@v2
      - run: |
          arduino-cli config init
          arduino-cli config add board_manager.additional_urls https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json
          arduino-cli core update-index
          arduino-cli core install STMicroelectronics:stm32
          arduino-cli lib install "Blues Wireless Notecard" "OneWire" "DallasTemperature" "STM32duino Low Power"
          cp firmware/beaver_baffler/config.example.h firmware/beaver_baffler/config.h
          arduino-cli compile --fqbn "STMicroelectronics:stm32:Blues:pnum=CYGNET,usb=CDCgen" firmware/beaver_baffler
```

## 9. Over-the-air update

The Notecard can install new firmware on the STM32 by itself. See [software.md](software.md#over-the-air-updates) for how it works. The firmware turns this on at every boot, so there's nothing to set up on the board.

**One-time:** install the Notecard CLI (it also installs the Notehub CLI):

```bash
brew install --cask blues/note-cli/note-cli
```

Windows and Linux: download it from <https://github.com/blues/note-cli/releases>, or see <https://dev.blues.io/tools-and-sdks/notecard-cli/>.

**Each update:**

1. Build to a folder, with the `config.h` settings you want on the box (for example field timing and `USE_DEEP_SLEEP true`):

```bash
arduino-cli compile --fqbn "$FQBN" --output-dir build/beaver_baffler firmware/beaver_baffler
```

2. Wrap the `.bin` for the Notecard. `0x8000000` is where the STM32's program starts in flash. Give the file a name with the version in it, because Notehub uses the file name to tell versions apart:

```bash
notecard -output beaver_baffler-v1.1.binpack -binpack stm32 0x8000000:build/beaver_baffler/beaver_baffler.ino.bin
```

   Use the `.bin` file, never the `.elf`. With an `.elf` the command still works, but the board won't start after the update.

3. In Notehub: **Firmware → Upload firmware**, choose the `.binpack` file, and enter a version number (required).
4. **Devices → Host Firmware** tab → select the box → **Update** → pick the version → **Apply**.
5. Watch the **Status** on the Host Firmware tab until it says **Completed**. Then check that new `data.qo` events still arrive.

The Notecard only starts the download at its next inbound sync, so on the field timing it can take up to 12 hours.

## References

- STM32duino core: <https://github.com/stm32duino/Arduino_Core_STM32>
- note-arduino: <https://github.com/blues/note-arduino>
