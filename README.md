# Projector/TV OK — LilyGo T-Embed (Flipper-Zero-ESP32-Port)

**Nicht für den offiziellen Flipper Zero** — diese App ist für den
[Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port) auf dem
**LilyGo T-Embed CC1101 (Plus)** gebaut und getestet.

Ein TV-B-Gone fürs Bestätigen: Die App sendet nacheinander die **OK/Enter/Select**-Taste
aller Beamer- und/oder TV-Fernbedienungen aus [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB)
(`Projectors/`, `TVs/`). Die häufigsten Marken kommen zuerst.

Startbildschirm: mit dem Rad **Beamer (61)**, **TV (102)** oder **Beamer + TV (163)** wählen, Klick startet.

Ziel-Firmware: [Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port)
auf dem LilyGo T-Embed CC1101 (Plus).

## Installation
`dist/projector_ok.fap` nach `/ext/apps/Infrared/` auf die SD-Karte kopieren
(z. B. per USB-Storage, Web-Filesystem oder qT-Embed).

## Bedienung (T-Embed)
| Eingabe | Wirkung |
|---|---|
| Rad drehen (Startbildschirm) | Beamer / TV / Beide wählen |
| Rad klicken (OK) | Start / Pause / Weiter (nach dem Ende: von vorn) |
| Rad lange drücken | (pausiert) angezeigten Code nochmal senden |
| Rad drehen | läuft: Pause zwischen Codes ändern (40–2500 ms, Standard 250 ms); pausiert: vorheriger/nächster Code |
| Seitentaste (Back) | läuft: Pause; pausiert/fertig: zurück zum Startbildschirm; dort: beenden. Lang: beenden |

Pausieren lässt den **zuletzt gesendeten** Code auf dem Display stehen: Reagiert der
Beamer, sofort pausieren – dann sieht man Marke/Code und kann ihn mit langem Klick wiederholen.

Der IR-Ausgang (interne LED oder externer Pin) folgt *Infrared → Settings* der Firmware.

## Reihenfolge
**Beamer:** Epson, BenQ, Optoma, ViewSonic, Sony, NEC, Panasonic, LG, Canon, Maxell, Casio, InFocus,
Vivitek, Samsung, Sharp, Philips, Eiki, Promethean, SMART, dann Budget-Heimbeamer
(Yaber, Vankyo, Anker, WiMiUS, Wanbo, …), dann der Rest alphabetisch, „BrandUnknown“ zuletzt.
Innerhalb einer Marke: echte OK/Enter-Namen vor Select/Center, dann Codes, die in mehr
Fernbedienungen vorkommen. Doppelte Codes werden nur einmal gesendet
(101 Tasten → 61 Codes, 39 Marken). Acer hat in der IRDB keine OK-Taste.

**TV:** Samsung, LG, TCL, Hisense, Sony, Xiaomi, Philips, Panasonic, Sharp, Toshiba, Vizio,
Grundig, Telefunken, Hitachi, JVC, RCA, …, Rest alphabetisch (331 Tasten → 102 Codes, 54 Marken).

## Neu bauen
```sh
# Signale aus aktueller IRDB erzeugen
python3 tools/gen_signals.py <Flipper-IRDB> signals.h
# Ordner nach <Flipper-Zero-ESP32-Port>/applications_user/projector_ok kopieren, dann dort:
./buildFap.sh applications_user/projector_ok   # -> build_t_embed/fap/projector_ok.fap
```
Wichtig: gegen das **Release, das auf dem Gerät läuft** bauen (z. B. Tag `v2.0.0`), nicht gegen den
neuesten `main`-Stand – sonst fehlen Firmware-Funktionen und die App stürzt beim Öffnen ab.
(Benötigt ESP-IDF v5.4.1 und einmal `idf.py ... reconfigure` für `build_t_embed`, siehe
`buildAndFlash_T-Embed.sh`.) Markenreihenfolge und Tastennamen stehen oben in `tools/gen_signals.py`.
