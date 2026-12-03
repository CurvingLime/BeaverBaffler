# Beaver Baffler Water-Level Monitor

FLL innovation project, **Programming Penguins**, 2026 season.

A beaver dam is pushing the water too high behind a man-made dam. The Beaver Baffler is a solar-powered cellular sensor that measures that water level every 15 minutes and sends it to a cloud dashboard. The city and the team get an alert when the water nears the top of the dam.

## How it works

```
A02YYUW ultrasonic ──UART──┐
DS18B20 temp probe ─1-Wire─┤
                           ├─► Notecarrier CX (STM32L433 runs this firmware)
10,050 mAh LiPo ───JST─────┤        │ I2C
Orayafid 5 V USB-C panel ──┘        ▼
                              Notecard Cell+WiFi ──cellular──► Notehub ──route──► Dashboard + alerts
```

The sensor hangs above the water, pointing straight down, and measures how far away the water surface is. The firmware turns that distance into "how high is the water above the dam's top edge" and sends it out over cellular.

## Docs

| I want to… | Read |
| --- | --- |
| Know the parts and how to wire them | [docs/hardware.md](docs/hardware.md) |
| Build and flash the board with the Arduino IDE (easiest) | [docs/arduino-ide.md](docs/arduino-ide.md) |
| Build and flash from the command line, or set up CI | [docs/developer-setup.md](docs/developer-setup.md) |
| Set up our Notehub project and connect the board to it | [docs/notehub.md](docs/notehub.md) |
| Understand the code, the Notecard and the dashboard | [docs/software.md](docs/software.md) |
| Test it and install it at the dam | [docs/testing-and-install.md](docs/testing-and-install.md) |
| Use Claude Code or another AI assistant | [CLAUDE.md](CLAUDE.md) |

## Repository layout

```
.
├── README.md                  # this file
├── CLAUDE.md                  # rules for AI assistants
├── .gitignore                 # keeps config.h and build/ out of git
├── .github/workflows/build.yml  # CI: compiles the firmware on every push
├── firmware/
│   └── beaver_baffler/        # the Arduino sketch (see docs/software.md)
└── docs/                      # setup guides, photos, wiring pictures, judging notes
```
