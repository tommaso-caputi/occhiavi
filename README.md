# Occhiavi

Portachiavi con due occhi animati su un piccolo OLED: li tocchi e cambiano espressione.

- **Scheda:** ESP32-C3 SuperMini
- **Display:** OLED 0,96" 128×64 I2C (SSD1306 o SH1106, riconosciuto da solo)
- **Touch:** modulo TTP223
- **Alimentazione:** LiPo 3,7 V con caricatore TP4056H USB-C e interruttore SS12D00
- **Dimensioni:** 32 × 56 × 24 mm

## Come si usa

| Gesto | Effetto |
|---|---|
| Tocco | felice |
| Doppio tocco | sorpresa |
| Tocco da 1 a 4 s | si addormenta (un tocco lo sveglia) |
| Tocco oltre 4 s | si spegne (deep sleep); tieni premuto circa 1 s per riaccenderlo |

## Cartelle

- `occhiavi/occhiavi.ino`: il firmware. Scheda "ESP32C3 Dev Module" con *USB CDC On Boot: Enabled*; non servono librerie.
- `debug_display/`: sketch per provare il display.
- `disegno.html`, `disegno-32x56.html`: disegni quotati per montarlo su millefori.

## Collegamenti

| Da | A |
|---|---|
| OLED SDA / SCL | GPIO6 / GPIO7 |
| TTP223 I/O | GPIO5 |
| OLED e TTP223 VCC | 3V3 |
| TP4056H OUT+ → interruttore → D1 (diodo 1N5817) | 5V dell'ESP32 (VSYS) |
