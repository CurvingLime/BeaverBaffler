# Notes for AI assistants (Claude Code)

Read this file, then the doc for whatever you're working on:

- [README.md](README.md): what the project is and how it works
- [docs/hardware.md](docs/hardware.md): parts, wiring, power rules
- [docs/arduino-ide.md](docs/arduino-ide.md): student step-by-step guide for the Arduino IDE (keep it in sync with developer-setup.md)
- [docs/developer-setup.md](docs/developer-setup.md): CLI tools, build, flash, serial monitor, CI
- [docs/notehub.md](docs/notehub.md): student guide to creating the Notehub project and connecting the board
- [docs/software.md](docs/software.md): firmware design, Notecard, cloud
- [docs/testing-and-install.md](docs/testing-and-install.md): bench tests and field install

## Rules

- **Audience:** middle-school students will read and modify this code. Use short functions, descriptive names and plenty of comments that explain *why*. Avoid clever C++.
- **Keep all Notecard code in `notecard_manager.*`.** `beaver_baffler.ino` and the sensor modules must not call `notecard.*` or note-c `J*` functions directly.
- **Use Note templates** for every Notefile. Use I2C for the Notecard.
- **Validate Notecard requests** against the Notecard API (Blues docs/MCP `api_validate`) before committing.
- **Never commit `config.h`** or a real Product UID. Keep `config.example.h` up to date when adding settings.
- **Make sure it compiles** with the `arduino-cli compile` command in [docs/developer-setup.md](docs/developer-setup.md) before saying a change is done.
- **Don't change power-related behavior** (sleep, sync mode, sensor power switching) unless asked. It is a deliberate final step.
- **If something is uncertain** (pin mapping, serial object name), check the STM32duino Cygnet variant files or the Blues docs (<https://dev.blues.io>) rather than guessing, and write a `TODO(verify)` comment.

## Hardware facts not to "fix"

- The board is a Notecarrier CX, built as the `Cygnet` part number.
- The sensor runs at 9600 baud.
- The DS18B20 is on `D5`.
- The battery goes in the JST jack.
- Nothing feeds `VMAIN`.
