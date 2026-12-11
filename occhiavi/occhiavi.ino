// Occhiavi: portachiavi con occhi animati e sensore touch
// Scheda: ESP32-C3 Super Mini ("ESP32C3 Dev Module", USB CDC On Boot: Enabled)
// Nessuna libreria da installare.
//
//   OLED   VCC -> 3V3   GND -> GND   SDA -> GPIO6   SCL -> GPIO7
//   TTP223 VCC -> 3V3   GND -> GND   I/O -> GPIO5
//
// Tocco: felice. Doppio tocco: sorpresa. Da 1 a 4 secondi: si addormenta.
// Da addormentato resta acceso con le Z; un tocco qualsiasi lo sveglia.
// Oltre 4 secondi: si spegne (deep sleep). Per riaccenderlo tieni premuto circa un secondo.

#include <Wire.h>
#include "esp_sleep.h"

const int PIN_SDA = 6;
const int PIN_SCL = 7;
const int PIN_TOUCH = 5;  // deve essere tra GPIO0 e GPIO5 per svegliare l'ESP32-C3
const int PIN_LED = 8;    // acceso quando e' LOW

const uint32_t TOCCO_LUNGO = 1000;   // ms
const uint32_t TOCCO_SPEGNI = 4000;  // ms
const uint32_t DOPPIO_TOCCO = 300;   // attesa massima tra due tocchi
const uint32_t SONNO_DOPO = 30000;   // senza tocchi si addormenta; 0 = mai. Non vale se e' collegato al computer
const uint32_t SPEGNI_DOPO = 0;        // ms di sonno dopo cui si spegne lo schermo (deep sleep); 0 = mai

const bool CAPOVOLTO = true;           // ruota l'immagine di 180 gradi
const float DURATA = 2.5;             // quanto durano le espressioni: piu' alto = piu' a lungo
const bool DEBUG_TOUCH = true;         // scrive i tocchi sul monitor seriale (115200)

uint8_t addr = 0;       // indirizzo del display, 0 = non trovato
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
const Posa FELICE[] = {
  {0, -5, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220}, {0, 3, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220},
  {0, -5, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220}, {0, 3, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220},
  {0, -5, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220}, {0, 3, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220},
  {0, -5, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220}, {0, 3, 38, 30, 38, 30, 0, 0, 20, NIENTE, 220},
  {0, 0, 38, 30, 38, 30, 0, 0, 20, NIENTE, 800}};
const Posa OCCHIOLINO[] = {NORMALE(400), {0, 0, 36, 42, 38, 5, 0, 0, 0, NIENTE, 450}, NORMALE(500)};
const Posa SORPRESA[] = {{0, 0, 22, 22, 22, 22, 0, 0, 0, NIENTE, 180}, {0, 0, 42, 54, 42, 54, 0, 0, 0, NIENTE, 1000}, NORMALE(300)};
const Posa ARRABBIATO[] = {{0, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 600}, {-4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80},
                           {4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80}, {-4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80},
                           {4, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 80}, {0, 2, 38, 36, 38, 36, 20, 0, 0, NIENTE, 700}};
const Posa TRISTE[] = {{0, 5, 34, 34, 34, 34, 0, 18, 0, NIENTE, 900}, {-6, 9, 34, 32, 34, 32, 0, 18, 0, NIENTE, 900}, NORMALE(200)};
const Posa INNAMORATO[] = {
  CHIUSI(140), {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300},
  {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250}, {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300},
  {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250}, {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300},
  {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250}, {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300},
  {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250}, {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 300},
  {0, 0, 48, 46, 48, 46, 0, 0, 0, CUORI, 250}, {0, 0, 38, 36, 38, 36, 0, 0, 0, CUORI, 500},
  CHIUSI(140)};
const Posa CAPOGIRO[] = {
  {12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {8, 9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {0, 12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {-8, 9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {-12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {-8, -9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {0, -12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {8, -9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {8, 9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {0, 12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {-8, 9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {-12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {-8, -9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {0, -12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {8, -9, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110},
  {12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 110}, {0, 12, 28, 28, 28, 28, 0, 0, 0, NIENTE, 160},
  {-12, 0, 28, 28, 28, 28, 0, 0, 0, NIENTE, 160}, NORMALE(400)};
const Posa ADDORMENTA[] = {{0, 6, 36, 20, 36, 20, 0, 0, 0, NIENTE, 700}, {0, 4, 36, 26, 36, 26, 0, 0, 0, NIENTE, 400},
                           {0, 14, 38, 4, 38, 4, 0, 0, 0, ZZZ, 2000}};
const Posa DORME[] = {{0, 12, 40, 6, 40, 6, 0, 0, 0, ZZZ, 2000}, {0, 14, 38, 4, 38, 4, 0, 0, 0, ZZZ, 2000}};  // respira
const Posa SVEGLIA[] = {CHIUSI(300), {0, -2, 40, 50, 40, 50, 0, 0, 0, NIENTE, 500}, NORMALE(400), CHIUSI(120), NORMALE(400)};

// Stesso ordine nelle due liste. Da A_OCCHIOLINO in poi sono le espressioni che fa ogni tanto da solo.
enum { A_SBATTE, A_GUARDA, A_FELICE, A_SORPRESA, A_ADDORMENTA, A_SVEGLIA, A_DORME,
       A_OCCHIOLINO, A_ARRABBIATO, A_TRISTE, A_INNAMORATO, A_CAPOGIRO, N_ANIM };
#define A(nome, p) {nome, p, sizeof(p) / sizeof(Posa)}
const Animazione ANIM[N_ANIM] = {A("sbatte gli occhi", SBATTE), A("si guarda intorno", GUARDA), A("felice", FELICE),
                                 A("sorpresa", SORPRESA), A("si addormenta", ADDORMENTA), A("si sveglia", SVEGLIA), A("dorme", DORME),
                                 A("occhiolino", OCCHIOLINO), A("arrabbiato", ARRABBIATO), A("triste", TRISTE),
                                 A("innamorato", INNAMORATO), A("capogiro", CAPOGIRO)};

int anim = A_SVEGLIA, passo = 0;
uint32_t inizio = 0, ultimo = 0;
float ora[9] = {0, 3, 38, 4, 38, 4, 0, 0, 0};  // posa attuale

// ---- TOUCH ----
enum { NESSUNO, SINGOLO, DOPPIO, LUNGO, SPEGNI };
bool premuto = false, giaLungo = false, giaSpento = false;
int tocchi = 0;
uint32_t cambio = 0, ultimoTocco = 0;

int leggiTouch() {
  uint32_t t = millis();
  bool adesso = digitalRead(PIN_TOUCH);
  if (adesso != premuto && t - cambio > 30) {
    if (DEBUG_TOUCH) {
      if (adesso) Serial.println("[touch] premuto");
      else Serial.printf("[touch] rilasciato dopo %lu ms\n", (unsigned long)(t - cambio));
    }
    premuto = adesso;
    cambio = ultimoTocco = t;
    if (premuto) giaLungo = giaSpento = false;
    else if (!giaLungo) tocchi++;
  }
  if (premuto && !giaLungo && t - cambio >= TOCCO_LUNGO) {
    giaLungo = true;
    tocchi = 0;
    if (DEBUG_TOUCH) Serial.println("[touch] -> tocco lungo");
    return LUNGO;
  }
  if (premuto && !giaSpento && t - cambio >= TOCCO_SPEGNI) {
    giaSpento = true;
    if (DEBUG_TOUCH) Serial.println("[touch] -> spegnimento, puoi lasciare");
    return SPEGNI;
  }
  if (!premuto && tocchi && t - cambio > DOPPIO_TOCCO) {
    int n = tocchi;
    tocchi = 0;
    if (DEBUG_TOUCH) Serial.println(n > 1 ? "[touch] -> doppio tocco" : "[touch] -> tocco singolo");
    return n > 1 ? DOPPIO : SINGOLO;
  }
  return NESSUNO;
}

// ---- DISPLAY ----
bool cmd(uint8_t c) {
  Wire.beginTransmission(addr);
  Wire.write(0x00);
  Wire.write(c);
  return Wire.endTransmission() == 0;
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

bool accendi() {
  const uint8_t seq[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
                         (uint8_t)(CAPOVOLTO ? 0xA0 : 0xA1), (uint8_t)(CAPOVOLTO ? 0xC0 : 0xC8),
                         0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6};
  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  Wire.setTimeOut(50);
  for (uint8_t a : {0x3C, 0x3D}) {
    addr = a;
    bool ok = true;
    for (uint8_t c : seq) ok = ok && cmd(c);
    if (!ok) continue;
    Wire.setClock(veloce ? 400000 : 100000);
    tutto = true;
    disegna(NIENTE);
    if (invia() && cmd(0xAF)) return true;  // si accende solo quando l'immagine e' pronta
  }
  addr = 0;
  return false;
}

// ---- SONNO ----
void dormi() {
  if (addr) {
    cmd(0xAE);
    cmd(0x8D);
    cmd(0x10);
  }
  digitalWrite(PIN_LED, HIGH);
  while (digitalRead(PIN_TOUCH)) delay(20);  // se il dito e' ancora li' si sveglierebbe subito
  delay(100);
  esp_deep_sleep_enable_gpio_wakeup(1ULL << PIN_TOUCH, ESP_GPIO_WAKEUP_GPIO_HIGH);
  esp_deep_sleep_start();
}

void avvia(int a) {
  if (a != A_DORME || anim != A_DORME) Serial.println(ANIM[a].nome);
  anim = a;
  passo = 0;
  inizio = millis();
}

// Allunga le pose lunghe; battiti di ciglia e movimenti veloci restano rapidi
uint32_t durata() {
  uint32_t ms = ANIM[anim].pose[passo].ms;
  bool espressione = anim < A_ADDORMENTA || anim >= A_OCCHIOLINO;
  return espressione && ms >= 400 ? ms * DURATA : ms;
}

int prossima() {
  if (anim == A_ADDORMENTA || anim == A_DORME) {
    if (SPEGNI_DOPO && millis() - ultimoTocco > SPEGNI_DOPO) dormi();
    return A_DORME;
  }
  if (SONNO_DOPO && millis() - ultimoTocco > SONNO_DOPO && !Serial.isPlugged()) return A_ADDORMENTA;
  int r = random(100);
  if (r < 45) return A_SBATTE;
  if (r < 75) return A_GUARDA;
  return random(A_OCCHIOLINO, N_ANIM);
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);
  pinMode(PIN_TOUCH, INPUT_PULLDOWN);

  // Svegliato dal touch: se il tocco e' breve (tasca, chiavi) torna a dormire
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO) {
    while (millis() < TOCCO_LUNGO) {
      if (!digitalRead(PIN_TOUCH)) dormi();
      delay(10);
    }
  }
  premuto = giaLungo = giaSpento = digitalRead(PIN_TOUCH);

  Serial.begin(115200);
  delay(100);
  while (!accendi()) {
    Serial.println("Display non trovato: controlla i fili");
    digitalWrite(PIN_LED, LOW);
    delay(200);
    digitalWrite(PIN_LED, HIGH);
    delay(800);
  }
  if (DEBUG_TOUCH) Serial.printf("[touch] GPIO%d all'avvio: %s\n", PIN_TOUCH, digitalRead(PIN_TOUCH) ? "ALTO (premuto)" : "BASSO (a riposo)");
  ultimo = ultimoTocco = millis();
  avvia(A_SVEGLIA);
}

void loop() {
  uint32_t adesso = millis();

  int gesto = leggiTouch();
  if (gesto == SPEGNI) dormi();
  else if (gesto != NESSUNO && (anim == A_ADDORMENTA || anim == A_DORME)) avvia(A_SVEGLIA);
  else if (gesto == LUNGO) avvia(A_ADDORMENTA);
  else if (gesto == SINGOLO) avvia(A_FELICE);
  else if (gesto == DOPPIO) avvia(A_SORPRESA);
  else if (adesso - inizio >= durata()) {
    if (passo + 1 < ANIM[anim].n) {
      passo++;
      inizio = adesso;
    } else avvia(prossima());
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
    Serial.println("Errore del display, riprovo");
    veloce = false;
    accendi();
    delay(200);
  }

  uint32_t speso = millis() - adesso;
  delay(speso < 25 ? 25 - speso : 1);
}
