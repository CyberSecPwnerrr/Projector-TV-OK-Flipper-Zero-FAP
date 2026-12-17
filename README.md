# Projector/TV OK — LilyGo T-Embed (Flipper-Zero-ESP32-Port)

**Not for the official Flipper Zero** — this app is built and tested for the
[Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port) on the
**LilyGo T-Embed CC1101 (Plus)**.

**Use case:** if your TV or projector supports Miracast, you can connect to it from your
phone/laptop via Samsung Smart View or Miracast — but mirroring only starts once you confirm
the "Allow screen mirroring?" prompt on the TV/projector itself. This app sends the OK button
of your device's remote blindly, so you can accept that prompt without having the original
remote at hand.

A TV-B-Gone for confirming: the app sends the **OK/Enter/Select** button of all
projector and/or TV remotes from [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB)
(`Projectors/`, `TVs/`) one after another. Most common brands come first.

Start screen: use the wheel to pick **Projectors (61)**, **TVs (102)** or **Projectors + TVs (163)**, click to start.

Target firmware: [Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port)
on the LilyGo T-Embed CC1101 (Plus).

## Installation
Copy `dist/projector_ok.fap` (see [Releases](../../releases)) to `/ext/apps/Infrared/`
on the SD card (e.g. via USB storage, the web filesystem, or qT-Embed).

## Controls (T-Embed)
| Input | Effect |
|---|---|
| Turn wheel (start screen) | Select Projectors / TVs / Both |
| Click wheel (OK) | Start / Pause / Resume (restarts from the top after the end) |
| Long-press wheel | (while paused) resend the shown code |
| Turn wheel | running: change pause between codes (40–2500 ms, default 250 ms); paused: previous/next code |
| Side button (Back) | running: pause; paused/finished: back to start screen; there: exit. Long press: exit |

Pausing leaves the **last sent** code on the display: if the projector reacts,
pause immediately — then you can see the brand/code and repeat it with a long click.

The IR output (internal LED or external pin) follows the firmware's *Infrared → Settings*.

## Order
**Projectors:** Epson, BenQ, Optoma, ViewSonic, Sony, NEC, Panasonic, LG, Canon, Maxell, Casio, InFocus,
Vivitek, Samsung, Sharp, Philips, Eiki, Promethean, SMART, then budget home projectors
(Yaber, Vankyo, Anker, WiMiUS, Wanbo, …), then the rest alphabetically, "BrandUnknown" last.
Within a brand: real OK/Enter names before Select/Center, then codes shared by more
remotes. Duplicate codes are sent only once
(101 buttons → 61 codes, 39 brands). Acer has no OK button in the IRDB.

**TVs:** Samsung, LG, TCL, Hisense, Sony, Xiaomi, Philips, Panasonic, Sharp, Toshiba, Vizio,
Grundig, Telefunken, Hitachi, JVC, RCA, …, rest alphabetically (331 buttons → 102 codes, 54 brands).

## Building
```sh
# Generate signals from the current IRDB
python3 tools/gen_signals.py <Flipper-IRDB> signals.h
# Copy the folder to <Flipper-Zero-ESP32-Port>/applications_user/projector_ok, then from there:
./buildFap.sh applications_user/projector_ok   # -> build_t_embed/fap/projector_ok.fap
```
Important: build against the **release running on the device** (e.g. tag `v2.0.0`), not the
latest `main` — otherwise firmware functions are missing and the app crashes on open.
(Requires ESP-IDF v5.4.1 and one `idf.py ... reconfigure` for `build_t_embed`, see
`buildAndFlash_T-Embed.sh`.) Brand order and button names are at the top of `tools/gen_signals.py`.
