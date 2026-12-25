# Projector / TV Remote for Flipper Zero

A Flipper Zero application (`.fap`) that cycles through infrared codes for projectors, TVs, and other devices until the target device responds.

Originally based on [HDMI1online/projector_ok](https://github.com/HDMI1online/projector_ok), developed for the ESP32 port on the LilyGo T-Embed. This version has been adapted for the Flipper Zero.

> **Status: Tested and working.** Confirmed to work on Momentum Firmware, official Flipper Zero firmware, and Unleashed. build with `ufbt` .

<p align="center">
  <img src="docs/menu.gif" alt="Projector / TV Remote menu demonstration" width="320" />
</p>

## Features

- Supports projectors, TVs, soundbars, streaming boxes, cable boxes, DVD and Blu-ray players.
- Sends common remote commands, including Power, OK, Mute, Volume, Source, Menu, Back, and directional buttons.
- Supports the internal IR LED and compatible external IR modules.
- Adjustable sending delay, repeat, and loop settings.
- Navigate between brands and available infrared codes.
- Save working codes for later use.
- Remembers application settings between sessions.

Available commands depend on the target device and its supported infrared codes.

## Installation

### Requirements

- Flipper Zero
- USB connection
- Python
- [ufbt](https://pypi.org/project/ufbt/)

Close qFlipper before building or launching the application.

### Build and launch

```sh
pip install ufbt
cd projector_ok
ufbt launch
```

### Build only

```sh
ufbt
```

The compiled application will be available at:

```text
dist/projector_ok.fap
```

Copy the file to the following directory on the Flipper Zero SD card:

```text
SD/apps/Infrared/projector_ok.fap
```

## Use Case: Miracast Confirmation

Some TVs and projectors support wireless screen mirroring through Miracast or features such as Samsung Smart View.

Starting a mirroring session may require confirmation through an "Allow screen mirroring?" prompt displayed on the TV or projector.

When the original remote is unavailable, this application can cycle through known infrared codes for the OK button in an attempt to accept the prompt.

This depends on the device using a supported infrared code for confirmation. It will not work with every display.

## Usage

1. Open **Apps > Infrared > Projector-TV Remote**.
2. Select **Target** and **Button** using Left and Right.
3. Select the IR output:
   - **Auto**: Uses an external module if detected; otherwise uses the internal IR LED.
   - **Internal**: Uses the Flipper Zero's built-in IR LED.
   - **Ext A7 (p2)**: Uses an external module connected to GPIO pin 2 (A7).
4. Point the Flipper Zero at the target device.
5. Select **Start** and press OK to begin sending codes.
6. When the device responds, press OK to pause.
7. Use Left or Right to navigate through codes. Press Up to resend the selected code.
8. Press Down to save a working code.

## Controls

| Screen | Input | Action |
|---|---|---|
| Menu | Up / Down | Select row |
| Menu | Left / Right | Change value |
| Menu | OK | Start or open Credits |
| Sending | OK / Back | Pause |
| Sending | Left / Right | Decrease / increase delay |
| Paused | Left / Right | Previous / next code |
| Paused | Hold Left / Right | Previous / next brand |
| Paused | Up | Resend selected code |
| Paused | Down / Hold OK | Save selected code |
| Paused | OK | Resume |
| Paused | Back | Return to menu |
| Any screen | Hold Back | Exit application |

Saved codes are written to:

```text
SD/infrared/Projector_OK_Saved.ir
```

## Rebuilding the Code Database

The infrared database can be regenerated using [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB).

```sh
git clone https://github.com/Lucaslhm/Flipper-IRDB
python3 tools/gen_db.py Flipper-IRDB files/db
```

## Credits

- **CyberSecPwnerrr** - Flipper Zero application and port.
- **HDMI1online** - Original ESP32 implementation for the LilyGo T-Embed.
- **Flipper-IRDB contributors** - Infrared code database.

See `docs/` for the applicable database license information.

## Disclaimer

Use this application only with devices you own or have explicit permission to control. Only use infrared commands in accordance with applicable laws and the rules governing the devices you operate.
