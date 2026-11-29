# Developer setup

How to get a computer ready to build the firmware and put it on the board.

The project builds with the **Arduino CLI** and the **STM32duino** core. The Arduino IDE 2 works too.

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
# Later, for deep sleep:
# arduino-cli lib install "STM32duino Low Power"
```

Check it:

```bash
arduino-cli core list          # STMicroelectronics:stm32 >= 2.9.0
arduino-cli lib list           # Blues Wireless Notecard, OneWire, DallasTemperature
```

### Using Arduino IDE 2 instead

1. **Settings → Additional boards manager URLs:** add the STM32duino URL above.
2. **Boards Manager:** install *STM32 MCU based boards*.
3. **Library Manager:** install *Blues Wireless Notecard*, *OneWire* and *DallasTemperature*.
4. **Tools → Board → STM32 MCU based boards → Blues boards**, then **Board part number → Cygnet**. The CX uses the same chip as the Cygnet.
5. **Tools → USB support → CDC (generic 'Serial' supersede U(S)ART)**.
6. **Tools → Upload method → STM32CubeProgrammer (DFU)**, or **(SWD)** with an STLINK.

## 3. Make your config file

Copy the example config and fill it in:

```bash
cp firmware/beaver_baffler/config.example.h firmware/beaver_baffler/config.h
```

`config.h` is in `.gitignore` and must never be committed.

| Setting | Meaning |
| --- | --- |
| `PRODUCT_UID` | From notehub.io → your project, e.g. `com.gmail.someone:beaver_baffler` |
| `SENSOR_TO_CREST_CM` | Tape-measured at install: sensor face down to the dam crest |
| `ALERT_LEVEL_CM` | Level above the crest that triggers an alert (agree it with the city) |
| `SAMPLE_INTERVAL_MIN` | Default `15` |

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
          arduino-cli lib install "Blues Wireless Notecard" "OneWire" "DallasTemperature"
          cp firmware/beaver_baffler/config.example.h firmware/beaver_baffler/config.h
          arduino-cli compile --fqbn "STMicroelectronics:stm32:Blues:pnum=CYGNET,usb=CDCgen" firmware/beaver_baffler
```

## References

- STM32duino core: <https://github.com/stm32duino/Arduino_Core_STM32>
- note-arduino: <https://github.com/blues/note-arduino>
