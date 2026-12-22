# Projector/TV Remote for Flipper Zero

## Build and run

```sh
ufbt
ufbt launch
```

The .fap is written to `dist/projector_ok.fap`. To copy it by hand, put it in `SD/apps/Infrared/`.

## Controls

| Screen | Input | Action |
|---|---|---|
| Menu | Up / Down | Select row |
| Menu | Left / Right | Change value |
| Menu | OK | Start, open Credits |
| Sending | OK or Back | Pause |
| Sending | Left / Right | Shorter / longer delay |
| Paused | Left / Right | Previous / next code |
| Paused | Hold Left / Right | Previous / next brand |
| Paused | Up | Send shown code again |
| Paused | Down or hold OK | Save code to `SD/infrared/Projector_OK_Saved.ir` |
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
- IR codes: Flipper-IRDB (license in `docs/`)

Use it only on devices you own or are allowed to control.
