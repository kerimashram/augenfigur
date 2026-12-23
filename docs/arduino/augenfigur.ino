/*
  augenfigur – animierte Roboter-Augen für ESP32-C3 Super Mini
  ---------------------------------------------------------------------------
  Board:   ESP32-C3 Super Mini (USB-C)
  Display: 0,71" rundes TFT 160x160, Treiber GC9D01   (Standard)
           oder 1,28" rund 240x240 (GC9A01)
           oder 0,99" Streifen 40x160 (GC9D01, ein Auge)

  Keine Bibliothek nötig: SPI ist im ESP32-Paket enthalten, die Augen
  rechnet augen.h, die Display-Initialisierung steht in displays.h.

  Verdrahtung (Modul -> ESP32-C3 Super Mini):
     VCC -> 3V3      GND -> GND
     SCL -> GPIO6    SDA -> GPIO7
     DC  -> GPIO4    CS  -> GPIO10
     RES -> GPIO3    BL  -> GPIO5  (nur wenn das Modul einen BL-Pin hat)

  Bedienung:
     BOOT-Taste (GPIO9) kurz   = nächste Stimmung
     BOOT-Taste lang (>1,2 s)  = Zufalls-Stimmungen alle 20 s an/aus
     Serieller Monitor 115200:  1..7 = Stimmung, a = Zufall, b = blinzeln,
                                p = anstupsen, h = Hilfe
*/

#include <SPI.h>
#include <Arduino.h>

// ---------------------------------------------------------------------------
// 1. Welches Display ist angeschlossen?  (genau eine Zeile einkommentieren)
// ---------------------------------------------------------------------------
#define DISPLAY_GC9D01_071          // 0,71" rund, 160x160  (GC9D01)
//#define DISPLAY_GC9A01_240        // 1,28" rund, 240x240  (GC9A01)
//#define DISPLAY_GC9D01_STRIP      // 0,99" Streifen, 40x160

#include "displays.h"
#include "augen.h"

#if defined(DISPLAY_GC9D01_071)
  #define TFT_W 160
  #define TFT_H 160
#elif defined(DISPLAY_GC9A01_240)
  #define TFT_W 240
  #define TFT_H 240
#else
  #define TFT_W 40
  #define TFT_H 160
#endif

// ---------------------------------------------------------------------------
// 2. Pins
// ---------------------------------------------------------------------------
#define PIN_SCL 6
#define PIN_SDA 7
#define PIN_MISO 2     // nicht beschaltet - nur ein freier Pin, damit SPI
                       // keine Standard-Pins belegt (die kollidieren könnten)
#define PIN_DC  4
#define PIN_CS  10
#define PIN_RST 3
#define PIN_BL  5      // -1 eintragen, wenn das Display keinen BL-Pin hat
#define PIN_BTN 9      // BOOT-Taste auf dem Board (nach GND)

// ---------------------------------------------------------------------------
// 3. Aussehen und Tempo
// ---------------------------------------------------------------------------
static const uint16_t COL_BG  = 0x0000;   // Hintergrund: schwarz
static const uint16_t COL_EYE = 0xFFFF;   // Augen: weiß
// Andere Farben (RGB565) zum Ausprobieren:
//   Eisblau 0x9FFF   Gelb 0xFFE0   Grün 0x07E0   Rot 0xF800   Lila 0xA81F
#define BRIGHTNESS 200                    // Helligkeit 0..255
#define FRAME_MS   33                     // 33 ms = 30 Bilder/s

// ---------------------------------------------------------------------------
static SPIClass    spi(FSPI);
static Face        face;
static uint16_t    lineBuf[TFT_W];
static uint8_t     rowBytes[TFT_W * 2];
static uint32_t    lastFrame = 0;
static bool        autoMood = false;
static uint32_t    nextAutoMood = 0;

// ---------------------------------------------------------------- SPI-Helfer
static inline void dcCommand() { digitalWrite(PIN_DC, LOW);  }
static inline void dcData()    { digitalWrite(PIN_DC, HIGH); }

static void sendCmd(uint8_t cmd) {
  digitalWrite(PIN_CS, LOW);
  dcCommand();
  spi.write(cmd);
  digitalWrite(PIN_CS, HIGH);
}

static void sendCmdData(const uint8_t *data, uint16_t len) {
  digitalWrite(PIN_CS, LOW);
  dcData();
  for (uint16_t i = 0; i < len; i++) spi.write(data[i]);
  digitalWrite(PIN_CS, HIGH);
}

static void setWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  uint8_t b[4];
  sendCmd(0x2A); b[0] = x0 >> 8; b[1] = x0 & 0xFF; b[2] = x1 >> 8; b[3] = x1 & 0xFF;
  sendCmdData(b, 4);
  sendCmd(0x2B); b[0] = y0 >> 8; b[1] = y0 & 0xFF; b[2] = y1 >> 8; b[3] = y1 & 0xFF;
  sendCmdData(b, 4);
}

// ------------------------------------------------------------------ Display
static void backlight(uint8_t val) {
#if PIN_BL >= 0
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BL, 5000, 8);
  ledcWrite(PIN_BL, val);
#else
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, val);
#endif
#endif
}

static void initDisplay() {
  pinMode(PIN_CS, OUTPUT);  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_DC, OUTPUT);  digitalWrite(PIN_DC, HIGH);
  pinMode(PIN_RST, OUTPUT); digitalWrite(PIN_RST, HIGH);

  // Hardware-Reset
  digitalWrite(PIN_RST, LOW);  delay(80);
  digitalWrite(PIN_RST, HIGH); delay(150);

  spi.begin(PIN_SCL, PIN_MISO, PIN_SDA, PIN_CS);
  spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));

  // Init-Tabelle aus displays.h abspielen
  uint16_t i = 0;
  while (i < sizeof(INIT_SEQ) && INIT_SEQ[i] != 0xFF) {
    uint8_t cmd = INIT_SEQ[i++];
    uint8_t len = INIT_SEQ[i++];
    sendCmd(cmd);
    if (len) { sendCmdData(&INIT_SEQ[i], len); i += len; }
    if (cmd == 0x11) delay(120);     // Sleep out: 120 ms warten
    if (cmd == 0x29) delay(20);
  }

  setWindow(0, 0, TFT_W - 1, TFT_H - 1);
  sendCmd(0x2C);                     // RAM-Schreiben starten
  dcData();                          // Datenmodus bleibt bis zum nächsten Befehl
  digitalWrite(PIN_CS, LOW);
  memset(rowBytes, 0, sizeof(rowBytes));
  for (int y = 0; y < TFT_H; y++) spi.writeBytes(rowBytes, TFT_W * 2);
  digitalWrite(PIN_CS, HIGH);

  backlight(BRIGHTNESS);
}

// -------------------------------------------------------------------- Hilfe
static void printHelp() {
  Serial.println();
  Serial.println(F("=== Augenfigur ==="));
  for (int m = 0; m < FACE_NUM_MOODS; m++) {
    Serial.printf("  %d = %s\n", m + 1, MOODS[m].name);
  }
  Serial.println(F("  a = Zufalls-Stimmungen an/aus   b = blinzeln"));
  Serial.println(F("  p = anstupsen                   h = diese Hilfe"));
}

static void handleSerial() {
  while (Serial.available()) {
    int c = Serial.read();
    if (c >= '1' && c <= '9') {
      int m = c - '1';
      if (m < FACE_NUM_MOODS) { autoMood = false; face.setMood(m); }
    } else if (c == 'a') {
      autoMood = !autoMood; nextAutoMood = millis() + 20000;
      Serial.printf("Zufalls-Stimmungen: %s\n", autoMood ? "an" : "aus");
    } else if (c == 'b') {
      face.nextBlinkAt = millis();
    } else if (c == 'p') {
      face.poke();
    } else if (c == 'h' || c == '?') {
      printHelp();
    }
  }
}

// ------------------------------------------------------------------- Tasten
static void handleButton(uint32_t now) {
  static bool     down = false;
  static uint32_t downAt = 0;
  bool nowDown = (digitalRead(PIN_BTN) == LOW);
  if (nowDown && !down) { down = true; downAt = now; }
  else if (!nowDown && down) {
    down = false;
    uint32_t held = now - downAt;
    if (held > 1200) {
      autoMood = !autoMood; nextAutoMood = now + 20000;
      Serial.printf("Zufalls-Stimmungen: %s\n", autoMood ? "an" : "aus");
    } else if (held > 30) {
      autoMood = false;
      face.nextMood();
      Serial.printf("Stimmung: %s\n", MOODS[face.mood].name);
    }
  }
}

// -------------------------------------------------------------------- Setup
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BTN, INPUT_PULLUP);

  face.begin(TFT_W, TFT_H);
  face.colBg  = COL_BG;
  face.colEye = COL_EYE;
  face.setMood(0, true);

  initDisplay();
  delay(300);
  printHelp();
}

// --------------------------------------------------------------------- Loop
void loop() {
  uint32_t now = millis();
  handleButton(now);
  handleSerial();

  if (autoMood && (int32_t)(now - nextAutoMood) >= 0) {
    nextAutoMood = now + 20000 + (now % 5000);
    face.nextMood();
  }

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    face.update(now);

    // Ein komplettes Bild schicken: 0x2C, dann alle Zeilen hintereinander
    sendCmd(0x2C);
    digitalWrite(PIN_CS, LOW);
    dcData();
    for (int y = 0; y < TFT_H; y++) {
      face.renderRow(y, lineBuf);
      for (int x = 0; x < TFT_W; x++) {
        uint16_t c = lineBuf[x];
        rowBytes[2 * x]     = (uint8_t)(c >> 8);
        rowBytes[2 * x + 1] = (uint8_t)(c & 0xFF);
      }
      spi.writeBytes(rowBytes, TFT_W * 2);
    }
    digitalWrite(PIN_CS, HIGH);
  }
}
