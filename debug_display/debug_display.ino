// Occhiavi: diagnosi del display OLED 0,96" 128x64 I2C, poi occhi animati
// Scheda: ESP32-C3 Super Mini ("ESP32C3 Dev Module", USB CDC On Boot: Enabled)
// Monitor seriale: 115200. Nessuna libreria da installare.
//
//   OLED VCC -> 3V3     OLED SDA -> GPIO6
//   OLED GND -> GND     OLED SCL -> GPIO7
//
// LED della scheda: lampeggia = display non trovato, acceso fisso = trovato.
// Tasti dal monitor seriale: s = cambia SSD1306/SH1106, r = ripeti la diagnosi

#include <Wire.h>

const int PIN_SDA = 6;
const int PIN_SCL = 7;
const int PIN_LED = 8;  // acceso quando e' LOW

uint8_t addr = 0;       // 0 = display non trovato
uint8_t colOffset = 0;  // 0 = SSD1306, 2 = SH1106
uint8_t buf[1024];
uint8_t vecchio[1024];  // quello che c'e' gia' sullo schermo
bool tutto = true;      // rimanda l'intera schermata
bool veloce = true;     // I2C a 400 kHz; se da' errori scende a 100

// ---- ANIMAZIONI ----
// Ogni animazione e' una lista di pose; il passaggio da una all'altra e' graduale.
enum { NIENTE, CUORI, ZZZ };
struct Posa {
  int8_t dx, dy;              // spostamento degli occhi
  uint8_t wl, hl, wr, hr;     // larghezza e altezza, sinistro e destro
  int8_t in, out, bot;        // palpebra: lato naso, lato esterno, sorriso dal basso
  uint8_t extra;
  uint16_t ms;                // durata
};
struct Animazione {
  const char *nome;
  const Posa *pose;
  uint8_t n;
};
#define NORMALE(ms) {0, 0, 34, 40, 34, 40, 0, 0, 0, NIENTE, ms}
#define CHIUSI(ms) {0, 3, 38, 4, 38, 4, 0, 0, 0, NIENTE, ms}

const Posa SBATTE[] = {NORMALE(900), CHIUSI(120), NORMALE(250), CHIUSI(120), NORMALE(800)};
const Posa GUARDA[] = {{-14, 0, 36, 42, 30, 36, 0, 0, 0, NIENTE, 700}, {14, 0, 30, 36, 36, 42, 0, 0, 0, NIENTE, 700},
                       {0, -9, 34, 36, 34, 36, 0, 0, 0, NIENTE, 600}, {0, 10, 34, 32, 34, 32, 0, 0, 0, NIENTE, 600}, NORMALE(300)};
const Posa FELICE[] = {{0, -5, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220}, {0, 3, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220},
                       {0, -5, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220}, {0, 3, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220},
                       {0, 0, 38, 30, 38, 30, 0, 0, 20, NIENTE, 800}};
const Posa OCCHIOLINO[] = {NORMALE(400), {0, 0, 36, 42, 38, 5, 0, 0, 0, NIENTE, 450}, NORMALE(500)};
const Posa SORPRESA[] = {{0, 0, 22, 22, 22, 22, 0, 0, 0, NIENTE, 180}, {0, 0, 42, 54, 42, 54, 0, 0, 0, NIENTE, 1000}, NORMALE(300)};
const Posa ARRABBIATO[] = {{0, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 600}, {-4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80},
                           {4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80}, {-4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80},
                           {4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80}, {0, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 700}};
const Posa TRISTE[] = {{0, 5, 34, 34, 34, 34, 0, 18, 0, NIENTE, 900}, {-6, 9, 34, 32, 34, 32, 0, 18, 0, NIENTE, 900}, NORMALE(200)};
const Posa INNAMORATO[] = {CHIUSI(140), {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300}, {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250},
                           {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300}, {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250},
                           {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 500}, CHIUSI(140)};
const Posa CAPOGIRO[] = {{12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {8, 9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
                         {0, 12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {-8, 9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
                         {-12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {-8, -9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
                         {0, -12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {8, -9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
                         {12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {0, 12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 160},
                         {-12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 160}, NORMALE(400)};
const Posa SONNO[] = {{0, 6, 36, 20, 36, 20, 0, 0, 0, NIENTE, 700}, {0, 4, 36, 26, 36, 26, 0, 0, 0, NIENTE, 400},
                      {0, 14, 38, 4, 38, 4, 0, 0, 0, ZZZ, 4000}, {0, -2, 40, 50, 40, 50, 0, 0, 0, NIENTE, 500}, NORMALE(300)};

#define A(nome, p) {nome, p, sizeof(p) / sizeof(Posa)}
const Animazione ANIM[] = {A("sbatte gli occhi", SBATTE), A("si guarda intorno", GUARDA), A("felice", FELICE),
                           A("occhiolino", OCCHIOLINO), A("sorpresa", SORPRESA), A("arrabbiato", ARRABBIATO),
                           A("triste", TRISTE), A("innamorato", INNAMORATO), A("capogiro", CAPOGIRO), A("sonno", SONNO)};
const int N_ANIM = sizeof(ANIM) / sizeof(Animazione);

int anim = 0, passo = 0;
uint32_t inizio = 0, ultimo = 0;
float ora[9] = {0, 0, 34, 4, 34, 4, 0, 0, 0};  // posa attuale

// Con il pull-down interno la linea resta alta solo se il modulo
// e' alimentato e il filo e' collegato (il modulo ha i suoi pull-up).
bool lineaOk(int pin, const char *nome) {
  pinMode(pin, INPUT_PULLDOWN);
  delay(5);
  bool alta = digitalRead(pin);
  Serial.printf("  %s (GPIO%d): %s\n", nome, pin, alta ? "ok" : "BASSA");
  return alta;
}

uint8_t cerca(int sda, int scl) {
  Wire.end();
  Wire.begin(sda, scl, 100000);
  Wire.setTimeOut(50);
  uint8_t trovato = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  dispositivo a 0x%02X\n", a);
      if (a == 0x3C || a == 0x3D) trovato = a;
    }
  }
  return trovato;
}

bool cmd(uint8_t c) {
  Wire.beginTransmission(addr);
  Wire.write(0x00);
  Wire.write(c);
  return Wire.endTransmission() == 0;
}

bool accendi() {
  const uint8_t seq[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0xA1, 0xC8,
                         0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF};
  for (uint8_t c : seq)
    if (!cmd(c)) return false;
  return true;
}

void diagnosi() {
  Serial.println("\n=== Diagnosi display ===");
  addr = 0;
  Wire.end();
  Serial.println("1) Linee I2C");
  bool sda = lineaOk(PIN_SDA, "SDA"), scl = lineaOk(PIN_SCL, "SCL");
  if (!sda || !scl) Serial.println("  -> controlla VCC, GND e i fili sulle linee BASSE");

  Serial.println("2) Ricerca");
  addr = cerca(PIN_SDA, PIN_SCL);
  if (!addr) {
    Serial.println("  niente. Provo con SDA e SCL scambiati");
    if (cerca(PIN_SCL, PIN_SDA)) Serial.println("  -> TROVATO: SDA e SCL sono invertiti, scambia i due fili");
    else Serial.println("  -> nessun display: controlla alimentazione, saldature e fili");
    return;
  }

  Serial.println("3) Accensione");
  if (!accendi()) {
    Serial.println("  -> risponde ma perde i comandi: contatto instabile");
    addr = 0;
    return;
  }
  Serial.printf("  ok, display a 0x%02X. Animazioni:\n", addr);
  digitalWrite(PIN_LED, LOW);
  Wire.setClock(400000);
  veloce = tutto = true;
  anim = passo = 0;
  inizio = ultimo = millis();
  Serial.printf("  %s\n", ANIM[0].nome);
}

void px(int x, int y) {
  if (x >= 0 && x < 128 && y >= 0 && y < 64) buf[x + (y / 8) * 128] |= 1 << (y % 8);
}

// Manda solo i blocchi di 16 colonne cambiati: cosi' l'animazione e' fluida.
bool invia() {
  for (int i = 0; i < 1024; i += 16) {
    if (!tutto && !memcmp(buf + i, vecchio + i, 16)) continue;
    uint8_t col = i % 128 + colOffset;
    Wire.beginTransmission(addr);
    Wire.write(0x00);
    Wire.write(0xB0 | (i / 128));
    Wire.write(col & 0x0F);
    Wire.write(0x10 | (col >> 4));
    if (Wire.endTransmission() != 0) return false;
    Wire.beginTransmission(addr);
    Wire.write(0x40);
    Wire.write(buf + i, 16);
    if (Wire.endTransmission() != 0) return false;
  }
  memcpy(vecchio, buf, sizeof(buf));
  tutto = false;
  return true;
}

void occhio(float cx, float cy, float w, float h, bool sinistro) {
  int n = w;
  float y0 = cy - h / 2, y1 = cy + h / 2, r = min(12.0f, min(w, h) / 2);
  for (int i = 0; i < n; i++) {
    int d = min(i, n - 1 - i);
    float k = r - d - 0.5f, bordo = k > 0 ? r - sqrtf(r * r - k * k) : 0;
    float t = (float)i / (n - 1), u = 2 * t - 1;
    float lid = ora[7] + (ora[6] - ora[7]) * (sinistro ? t : 1 - t);
    int a = lroundf(y0 + max(bordo, lid)), b = lroundf(y1 - max(bordo, ora[8] * (1 - u * u)));
    for (int y = a; y < b; y++) px(lroundf(cx - w / 2) + i, y);
  }
}

void cuore(float cx, float cy, float w, float h) {
  for (int x = cx - w / 2; x <= cx + w / 2; x++)
    for (int y = cy - h / 2; y <= cy + h / 2; y++) {
      float u = (x - cx) * 2.4f / w, v = 0.1f - (y - cy) * 2.4f / h;
      float q = u * u + v * v - 1;
      if (q * q * q <= u * u * v * v * v) px(x, y);
    }
}

void zeta(int x, int y, int l) {
  for (int i = 0; i < l; i++) {
    px(x + i, y);
    px(x + i, y + l - 1);
    px(x + l - 1 - i, y + i);
  }
}

void disegna(uint8_t extra) {
  memset(buf, 0, sizeof(buf));
  float xl = 38 + ora[0], xr = 90 + ora[0], y = 32 + ora[1];
  if (extra == CUORI) {
    cuore(xl, y, ora[2], ora[3]);
    cuore(xr, y, ora[4], ora[5]);
    return;
  }
  occhio(xl, y, ora[2], ora[3], true);
  occhio(xr, y, ora[4], ora[5], false);
  if (extra == ZZZ) {
    int quante = (millis() - inizio) / 500 % 4;
    if (quante > 0) zeta(92, 24, 6);
    if (quante > 1) zeta(102, 14, 8);
    if (quante > 2) zeta(114, 2, 10);
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);
  Serial.begin(115200);
  while (!Serial && millis() < 3000) delay(10);
  diagnosi();
}

void loop() {
  if (!addr) {
    for (int i = 0; i < 10; i++) {
      digitalWrite(PIN_LED, i % 2);
      delay(300);
    }
    digitalWrite(PIN_LED, HIGH);
    diagnosi();
    return;
  }

  uint32_t adesso = millis();
  if (adesso - inizio >= ANIM[anim].pose[passo].ms) {
    inizio = adesso;
    if (++passo >= ANIM[anim].n) {
      passo = 0;
      anim = (anim + 1) % N_ANIM;
      Serial.printf("  %s\n", ANIM[anim].nome);
    }
  }

  // Avvicina la posa attuale a quella voluta
  const Posa &p = ANIM[anim].pose[passo];
  const float meta[9] = {(float)p.dx, (float)p.dy, (float)p.wl, (float)p.hl, (float)p.wr,
                         (float)p.hr, (float)p.in, (float)p.out, (float)p.bot};
  float k = 1 - expf(-(float)(adesso - ultimo) / 40);
  ultimo = adesso;
  for (int i = 0; i < 9; i++) ora[i] += (meta[i] - ora[i]) * k;

  disegna(p.extra);
  if (!invia()) {
    tutto = true;
    if (veloce) {
      Serial.println("  errori a 400 kHz, passo a 100 kHz");
      veloce = false;
      Wire.setClock(100000);
      return;
    }
    Serial.println("  -> CONTATTO PERSO: muovi i fili uno alla volta per trovare quello difettoso");
    digitalWrite(PIN_LED, HIGH);
    addr = 0;
    return;
  }

  int c = Serial.read();
  if (c == 's') {
    colOffset = colOffset ? 0 : 2;
    tutto = true;
    Serial.printf("  controller: %s\n", colOffset ? "SH1106" : "SSD1306");
  }
  if (c == 'r') diagnosi();

  uint32_t speso = millis() - adesso;
  delay(speso < 25 ? 25 - speso : 1);
}
