# Using the Arduino IDE

This is the easiest way to build the Beaver Baffler code and put it on the board. Follow these steps in order. You only do steps 1–3 once per computer.

If you'd rather type commands, or you're setting up the automatic build check, see [developer-setup.md](developer-setup.md) instead.

**You will need:**

- A computer (Mac, Windows or Linux)
- The Notecarrier CX board
- A USB-C cable that carries data (some cables only charge)

## 1. Install the programs

1. **Arduino IDE 2:** download it from <https://www.arduino.cc/en/software> and install it.
2. **STM32CubeProgrammer:** download it from <https://www.st.com/en/development-tools/stm32cubeprog.html> and install it **in the default folder**. ST makes you create a free account to download it, so ask an adult to help.

   The Arduino IDE uses this program to send your code to the board. Keep the default install folder, because that's where the IDE looks for it.

> **Why not STM32CubeCLT?** [developer-setup.md](developer-setup.md) tells command-line users to install STM32CubeCLT. On a Mac, the Arduino IDE can't find it when you open the IDE from the Dock, so uploads fail with `STM32CubeProgrammer not found`. Installing the STM32CubeProgrammer app in its default folder avoids that problem.

## 2. Add the STM32 boards

The Arduino IDE doesn't know about our board yet. We have to tell it where to download the board files.

1. Open the settings:
   - **Mac:** **Arduino IDE → Settings…**
   - **Windows / Linux:** **File → Preferences…**
2. Find **Additional boards manager URLs** and paste in this address:

   ```text
   https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json
   ```

   If something is already in the box, click the icon next to it and put the new address on its own line.
3. Click **OK**.
4. Open the **Boards Manager**: click the board icon in the left sidebar, or use **Tools → Board → Boards Manager…**
5. Search for **STM32 MCU based boards** (by STMicroelectronics) and click **Install**. It's a big download, so give it a few minutes. You need version **2.9.0 or newer**.

## 3. Install the libraries

Libraries are code other people wrote that we reuse.

1. Open the **Library Manager**: click the books icon in the left sidebar, or use **Tools → Manage Libraries…**
2. Search for each of these and click **Install**. If it asks to install extra libraries it depends on, click **Install All**.

| Search for | What it's for |
| --- | --- |
| **Blues Wireless Notecard** | Talking to the Notecard (the cellular radio) |
| **OneWire** | The wire protocol the temperature probe uses |
| **DallasTemperature** | Reading the DS18B20 temperature probe |
| **STM32duino Low Power** | Deep sleep between readings, to save battery. Click **Install All** so it also installs **STM32duino RTC** |

## 4. Open a sketch

A "sketch" is an Arduino program. Each sketch is a folder with a `.ino` file inside that has **the same name** as the folder.

1. **File → Open…**
2. Go to where you downloaded this project and open one of these:
   - **Sensor test** (start here): `firmware/tests/ultrasonic_test/ultrasonic_test.ino`
   - **Main program:** `firmware/beaver_baffler/beaver_baffler.ino`

Every file in the sketch folder opens as a tab across the top of the window.

## 5. Make your `config.h` (main program only)

The sensor test doesn't need this step. The main program needs a file called `config.h` with our Notehub Product UID and the dam measurements.

We **never** put `config.h` on GitHub, because it holds our real settings. The `.gitignore` file keeps git from adding it by accident. Instead, the repository has `config.example.h`, which you copy:

1. In Finder (Mac) or File Explorer (Windows), open the `firmware/beaver_baffler` folder.
2. Copy `config.example.h` and rename the copy to **`config.h`**. Make sure it doesn't end up as `config.h.txt` or `config copy.h`.
3. Close and reopen the sketch in the Arduino IDE. A new `config.h` tab appears.
4. Click the `config.h` tab and fill in the settings. [developer-setup.md](developer-setup.md#3-make-your-config-file) explains what each one means. To get the `PRODUCT_UID`, follow [notehub.md](notehub.md).
5. The settings in the file are for the dam. For testing at your desk, change them to the "Bench testing" values shown in the file's comments. Otherwise the Serial Monitor stops after the first reading.

## 6. Pick the board settings

Open the **Tools** menu and set each of these. The IDE remembers them, so usually you only do this once.

| Tools menu item | Choose |
| --- | --- |
| **Board** | **STM32 MCU based boards → Blues boards** |
| **Board part number** | **Cygnet** |
| **USB support (if available)** | **CDC (generic 'Serial' supersede U(S)ART)** |
| **Upload method** | **STM32CubeProgrammer (DFU)** |

Leave everything else on its default setting.

**Why "Cygnet"?** Our board is a Notecarrier CX. It uses the same STM32 chip as the Blues Cygnet board, so we build for Cygnet. That's correct; it isn't a mistake.

**Why the USB setting?** It makes `Serial` mean "the USB cable to the computer," so our debug messages show up in the Serial Monitor.

**Using an STLINK programmer instead of USB-C?** Choose **STM32CubeProgrammer (SWD)** as the upload method. Then you can skip the button steps in step 8.

## 7. Verify (build without uploading)

Click the **✓ Verify** button (top left).

The IDE compiles your code, which means it turns it into instructions the chip understands. This doesn't need the board plugged in. Use it often to catch mistakes early.

- **It worked** if the bottom panel says something like `Sketch uses ... bytes`.
- **It failed** if you see orange error text. Scroll up to the **first** error; that's usually the real problem. The line number tells you where to look.

## 8. Upload to the board

The board has to be in its **bootloader** (a special "ready to receive code" mode) before every upload.

1. Find the small **DIP switch next to the CX's USB-C port** and set it to **`HST`**. In the `NC` position, the USB cable talks to the Notecard instead of the STM32 chip, and the upload can't find the board.
2. **Unplug the solar panel**, then connect the USB-C cable to the computer.
3. Put the board in bootloader mode:
   1. **Hold** the `BOOT` button.
   2. **Press and release** the `RST` button.
   3. **Let go of** `BOOT`.
4. Click the **→ Upload** button.

You don't need to choose a port for the upload. In bootloader mode, the board isn't a serial port, so it disappears from **Tools → Port**. That's normal.

<!-- TODO(verify): confirm IDE 2 uploads with DFU when no port is selected. The core's DFU upload command doesn't use the port, so it should. -->

The upload worked when the bottom panel says **`File download complete`** and then **`Start operation achieved successfully`**. The board restarts and runs your new program.

**Remember:** you have to do the `BOOT` + `RST` steps **every time** before you click Upload.

## 9. Watch the Serial Monitor

The Serial Monitor shows the messages our program prints with `Serial.println(...)`.

1. **Tools → Port:** pick the board's port. On a Mac it looks like `/dev/cu.usbmodem...`; on Windows it's a `COM` port. The port only shows up after the board is running a program, not while it's in bootloader mode.
2. **Tools → Serial Monitor** (or the magnifying-glass icon, top right).
3. In the Serial Monitor's toolbar, set the speed to **115200 baud**.
4. Press `RST` on the board to restart the program and see its first messages.

The sensor test waits about 5 seconds for the Serial Monitor to open, so you usually won't miss anything. If you do, just press `RST` again.

**Note:** 115200 is the speed between the board and the computer. The ultrasonic sensor talks to the board at 9600, which is set in the code. Those are two different connections, so it's fine that they use different speeds.

## 10. Your first test

Do the sensor bench test from [testing-and-install.md](testing-and-install.md):

1. Wire the ultrasonic sensor (see [hardware.md](hardware.md)).
2. Open `ultrasonic_test`, then **Verify** and **Upload** it (steps 7–8).
3. Open the Serial Monitor (step 9).
4. Hold a book flat under the sensor at 30, 100 and 200 cm. The `median` lines should be within about 2 cm of your tape measure.

## Troubleshooting

| What you see | What's wrong | Fix |
| --- | --- | --- |
| `STM32CubeProgrammer not found` | The IDE can't find the upload program | Install the STM32CubeProgrammer app in its default folder (step 1), then restart the IDE |
| An error saying no DFU device was found | The board isn't in bootloader mode | Redo `BOOT` + `RST` (step 8), then click Upload again right away |
| Still no DFU device after redoing the buttons | The DIP switch is on `NC`, or the cable only charges | Set the switch to `HST`, or try another USB-C cable |
| Port is called `usbmodemNOTE1` | The DIP switch is on `NC`, so you're talking to the Notecard | Set the switch to `HST` |
| Board is missing from **Tools → Port** | It's in bootloader mode, or it's not plugged in | Press `RST` (without `BOOT`) to run the program |
| Serial Monitor shows garbage characters | Wrong speed | Set the speed to 115200 baud |
| Serial Monitor is blank | The program printed before you opened the monitor | Press `RST` |
| Serial Monitor stops after the first reading | `USE_DEEP_SLEEP` is `true` in `config.h`, and USB doesn't survive deep sleep | Normal at the dam. Set it to `false` while debugging |
| `config.h: No such file or directory` | You skipped step 5 | Make `config.h` from `config.example.h` |
| `... .h: No such file or directory` (some other file) | A library isn't installed | Install it in the Library Manager (step 3) |
| **Blues boards** isn't in the Board menu | The STM32 boards aren't installed, or they're too old | Redo step 2 and check you have version 2.9.0 or newer |

## Talking to the Notecard directly (optional)

Set the DIP switch to `NC` and the USB-C cable connects to the Notecard instead of the STM32 chip. Then open <https://dev.blues.io/terminal> in Chrome to send it commands like `{"req":"card.version"}`. Set the switch back to `HST` before you upload again.
