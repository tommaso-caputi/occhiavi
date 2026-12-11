# Occhiavi

Portachiavi con due occhi animati su un piccolo OLED: li tocchi e cambiano espressione.

- **Scheda:** ESP32-C3 SuperMini
- **Display:** OLED 0,96" 128×64 I2C (SSD1306 o SH1106, riconosciuto da solo)
- **Touch:** modulo TTP223
- **Alimentazione:** LiPo 3,7 V con caricatore TP4056H USB-C e interruttore SS12D00
- **Dimensioni:** 32 × 56 × 24 mm

![Occhiavi montato](render/render-montato.png)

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
- `pcb/`: le due basette (fronte e retro) in KiCad, generate da `pcb/genera_pcb.py`.
- `render/`: scena 3D (three.js), render e video del montaggio.

## Render

| Retro | Esploso |
|---|---|
| ![Retro](render/render-retro.png) | ![Esploso](render/render-esploso.png) |

🎬 **[Video del montaggio](render/assemblaggio.mp4)** (36 s): i passi di saldatura in ordine, dai moduli del fronte alla batteria.

Le basette nel 3D sono costruite dai dati di `pcb/genera_pcb.py`; i moduli sono modelli semplificati. Per rifare render e video:

```sh
cd render
npm install
python3 esporta.py
python3 -m http.server 8765 &
node cattura.mjs still   # le tre immagini
node cattura.mjs video   # assemblaggio.mp4 (serve ffmpeg)
```

Aprendo `http://localhost:8765/scena.html` l'animazione gira dal vivo nel browser.

## Collegamenti

| Da | A |
|---|---|
| OLED SDA / SCL | GPIO6 / GPIO7 |
| TTP223 I/O | GPIO5 |
| OLED e TTP223 VCC | 3V3 |
| TP4056H OUT+ → interruttore → D1 | 5V dell'ESP32 (VSYS) |

## PCB

Due basette da 32 × 56 mm che sostituiscono le millefori. Sopra ci si saldano gli stessi moduli e la batteria sta in mezzo, a 11 mm.

- **Fronte:** ESP32-C3 SuperMini (USB in basso), OLED, TTP223.
- **Retro:** TP4056H, interruttore, fori per la LiPo (+ e −).
- Le basette si collegano con due fili rigidi (GND e VSYS); altri tre agli angoli fanno da distanziali.
- **D1 (1N5817)** impedisce che i 5 V della USB dell'ESP32 arrivino alla batteria quando l'interruttore è acceso. Al suo posto si può chiudere **JP1** con lo stagno: la batteria dura un po' di più, ma allora non va collegata la USB dell'ESP32 con l'interruttore acceso.

Per rigenerare i file KiCad e l'anteprima:

```sh
cd pcb
python3 genera_pcb.py
python3 anteprima.py
```

![Anteprima delle basette](pcb/anteprima.svg)

> **Stato:** versione 1, non ancora ordinata. Prima dell'ordine vanno verificati sui moduli veri l'ordine dei pin di SuperMini, OLED e TTP223 e la posizione dei pad del TP4056H. Poi va lanciato il controllo DRC di KiCad.
