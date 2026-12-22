# Projector/TV Remote for Flipper Zero

A Flipper Zero `.fap` that sends infrared codes for projectors, TVs and other devices one after another until yours reacts.

Originally made from [HDMI1online/projector_ok](https://github.com/HDMI1online/projector_ok), which was built for the ESP32 port on the LilyGo T-Embed. This version is improved and runs on the Flipper Zero.

> **Not tested yet.** The code compiles against the official firmware headers, but it has not been built with `ufbt` or run on a Flipper Zero.

![Menu (rendered on a computer)](docs/menu.png)

## Features

- Projectors, TVs, soundbars, streaming boxes, cable boxes, DVD/Blu-ray
- OK, Power, Mute, Volume, Source, Menu, Back and arrow buttons (not every device has every button)
- Internal IR or an external IR module
- Adjustable delay, repeat and loop
- Jump between brands and save a working code
- Remembers your settings

## Install

You need [ufbt](https://pypi.org/project/ufbt/) and a Flipper Zero connected by USB. Close qFlipper first.

```sh
pip install ufbt
cd projector_ok
ufbt launch
```

To only build, run `ufbt`. Copy `dist/projector_ok.fap` to `SD/apps/Infrared/`.

# Use case 
If your TV or projector supports Miracast, you can connect to it from your phone or laptop via Samsung Smart View or Miracast. However, mirroring only starts once you confirm the "Allow screen mirroring?" prompt on the TV/projector itself. This app blindly sends the OK button signal from known remote controls, allowing you to accept that prompt without having the original remote at hand.

## How to use

1. Open **Apps > Infrared > Projector-TV Remote**.
2. Pick **Target** and **Button** with Left/Right.
3. Pick **IR**:
   - **Auto**: uses an external module if one is detected, otherwise the internal LED
   - **Internal**: the Flipper's own IR LED
   - **Ext A7 (p2)**: external module with its signal on GPIO pin 2 (A7)
4. Point the Flipper at the device, select **Start** and press OK.
5. When the device reacts, press OK to pause. Step back with Left and resend with Up until you find the right code.
6. Press Down to save it.

## Controls

| Screen | Input | Action |
|---|---|---|
| Menu | Up / Down | Select row |
| Menu | Left / Right | Change value |
| Menu | OK | Start or open Credits |
| Sending | OK or Back | Pause |
| Sending | Left / Right | Shorter / longer delay |
| Paused | Left / Right | Previous / next code |
| Paused | Hold Left / Right | Previous / next brand |
| Paused | Up | Send shown code again |
| Paused | Down or hold OK | Save to `SD/infrared/Projector_OK_Saved.ir` |
| Paused | OK | Resume |
| Paused | Back | Menu |
| Any | Hold Back | Exit |

## Rebuild the code database

```sh
git clone https://github.com/Lucaslhm/Flipper-IRDB
python3 tools/gen_db.py Flipper-IRDB files/db
```

## Credits

- Cybersecpwnerrr (Flipper Zero Fap)
- HDMI1online (Esp32 Port T Embed)
- IR codes: [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB), license in `docs/`

Use it only on devices you own or are allowed to control.
