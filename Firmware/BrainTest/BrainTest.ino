// ============================================================
//  CLIQMOD — Brain bring-up test v1.0
//  ESP32-S3 DevKit — Arduino IDE
// ============================================================
//
//  Flash this on a newly soldered brain before Brain.ino. It checks the wiring and
//  shows the results on the OLED and on the serial monitor (115200 baud):
//
//    - solder bridges between any two of the brain's signal pins, and pins tied to GND
//    - the 4.7k pull-ups on both I2C buses and the 10k pull-ups on both INT lines
//    - the OLED itself: if you can read the screen, it's wired right, and the frame
//      round the edge should touch all four sides
//    - the encoder: turn it one click at a time; the screen shows the steps per click
//    - the encoder's press and both buttons: each press is counted
//    - each side connector: plug a module (or the Pico simulator) in and send r; the
//      brain should find it at 0x08
//
//  It doesn't start WiFi, the USB keyboard or MIDI, and it doesn't read or write the
//  brain's saved settings. Flash Brain.ino again when everything passes.
//
//  Serial commands (any line ending):
//    r   run every check again (pins, pull-ups, both buses)
//    a   switch both ADDR pins between low and high, to check them with a multimeter
//        at the connector pads (high = 3.3 V)
//    i   print the current state
//    h   help
//
//  LIBRARIES: U8g2 by oliver (tested 2.36.19), OLED build only.
//  BOARD SETTINGS: the same as Brain.ino (ESP32S3 Dev Module, USB CDC On Boot: Enabled).
//
// ============================================================

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>

#ifndef USE_OLED
#define USE_OLED 1          // 0 for the LCD brain: the results go to the serial monitor only
#endif
#define OLED_IS_SSD1306 0   // as in Brain.ino: 1 for a 128x64 SSD1306 SPI module

#if USE_OLED
#include <U8g2lib.h>
#endif

// ── Pins: the same as Brain.ino. Change both together. ──────────────────
#define OLED_SCK   39   // D0
#define OLED_MOSI  40   // D1
#define OLED_CS    41
#define OLED_DC    42
#define OLED_RES   2

#define ENC_CLK    4
#define ENC_DT     5
#define ENC_SW     6
#define BTN_LEFT   7
#define BTN_RIGHT  15
#define SDA_LEFT   10
#define SCL_LEFT   11
#define SDA_RIGHT  12
#define SCL_RIGHT  13
#define INT_LEFT   16
#define INT_RIGHT  17
#define ADDR_LEFT  18
#define ADDR_RIGHT 21

#define MODULE_DEFAULT_ADDR 0x08   // an enabled module without an address answers here
#define DEBOUNCE_MS 25
#define REST_MS     150            // the encoder is resting in a detent once it's this still

TwoWire &WireLeft  = Wire;
TwoWire &WireRight = Wire1;

// ── Pin checks ──────────────────────────────────────────────────────────
// PULLED: the board pulls it up to 3.3 V (I2C 4.7k, INT 10k), so it reads high on its own.
// FLOAT:  nothing on the board pulls it (switches to GND, the encoder, ADDR).
// OLED:   goes to the OLED module, which may have resistors of its own.
enum PinKind : uint8_t { PULLED, FLOAT, OLED };

struct TestPin { uint8_t gpio; const char *name; PinKind kind; };

static const TestPin PINS[] = {
  { ENC_CLK,    "ENC CLK",  FLOAT  },
  { ENC_DT,     "ENC DT",   FLOAT  },
  { ENC_SW,     "ENC SW",   FLOAT  },
  { BTN_LEFT,   "BTN L",    FLOAT  },
  { BTN_RIGHT,  "BTN R",    FLOAT  },
  { SDA_LEFT,   "SDA L",    PULLED },
  { SCL_LEFT,   "SCL L",    PULLED },
  { SDA_RIGHT,  "SDA R",    PULLED },
  { SCL_RIGHT,  "SCL R",    PULLED },
  { INT_LEFT,   "INT L",    PULLED },
  { INT_RIGHT,  "INT R",    PULLED },
  { ADDR_LEFT,  "ADDR L",   FLOAT  },
  { ADDR_RIGHT, "ADDR R",   FLOAT  },
  { OLED_SCK,   "OLED D0",  OLED   },
  { OLED_MOSI,  "OLED D1",  OLED   },
  { OLED_CS,    "OLED CS",  OLED   },
  { OLED_DC,    "OLED DC",  OLED   },
  { OLED_RES,   "OLED RES", OLED   },
};
static const int NPINS = sizeof(PINS) / sizeof(PINS[0]);
static const int MAX_BRIDGES = 12;

bool pullMissing[NPINS];   // PULLED pin that reads low against the internal pull-down
bool pulledHigh[NPINS];    // FLOAT pin that reads high against the internal pull-down
bool tiedLow[NPINS];       // reads low against the internal pull-up
uint8_t bridgeA[MAX_BRIDGES], bridgeB[MAX_BRIDGES];
int  bridgeCount = 0;
bool lastCheckHadOled = false;   // the OLED's pins are only checked at power-up

// ── Side connectors ─────────────────────────────────────────────────────
struct Side {
  const char *name;
  TwoWire    &bus;
  uint8_t     sda, scl, intPin, addrPin;
  bool        idleHigh;    // SDA and SCL both read high before the scan
  uint8_t     found[8];
  uint8_t     nFound;
  bool        addrHigh;
  bool        intLevel;
};
Side sides[2] = {
  { "Left",  WireLeft,  SDA_LEFT,  SCL_LEFT,  INT_LEFT,  ADDR_LEFT,  false, {0}, 0, false, true },
  { "Right", WireRight, SDA_RIGHT, SCL_RIGHT, INT_RIGHT, ADDR_RIGHT, false, {0}, 0, false, true },
};

// ── Encoder and buttons ─────────────────────────────────────────────────
// Quadrature table, state = (CLK << 1) | DT. Negated below so that clockwise counts up,
// the way Brain.ino counts it (11 -> 10 is clockwise there).
static const int8_t QDEC[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };
uint8_t       encState;
long          encCount = 0, encAtRest = 0;
int           lastTurn = 0;            // steps in the last turn, from one rest to the next
uint8_t       lastRest = 0b11;
uint8_t       restsSeen = 0;           // bit 0: rested on 11, bit 1: on 00, bit 2: elsewhere
uint32_t      encSkips = 0;            // two-bit jumps: the loop missed a step, or bounce
bool          restWarned = false;
bool          encMoving = false;
unsigned long encLastChange = 0;

struct Button { uint8_t pin; const char *name; bool state, last; unsigned long t; uint16_t presses; };
Button buttons[3] = {
  { ENC_SW,    "Encoder press", false, false, 0, 0 },
  { BTN_LEFT,  "Left button",   false, false, 0, 0 },
  { BTN_RIGHT, "Right button",  false, false, 0, 0 },
};

// ── OLED ────────────────────────────────────────────────────────────────
#if USE_OLED
#if OLED_IS_SSD1306
U8G2_SSD1306_128X64_NONAME_F_4W_HW_SPI panel(U8G2_R0, OLED_CS, OLED_DC, OLED_RES);
#else
U8G2_SH1106_128X64_NONAME_F_4W_HW_SPI panel(U8G2_R0, OLED_CS, OLED_DC, OLED_RES);
#endif
bool screenDirty = true;
unsigned long lastDraw = 0;
#endif

// ── Helpers ─────────────────────────────────────────────────────────────
static bool skipPin(int i, bool withOled) { return PINS[i].kind == OLED && !withOled; }

static const char *restName(uint8_t s) {
  switch (s) { case 0b11: return "11"; case 0b00: return "00"; case 0b10: return "10"; default: return "01"; }
}

static const char *guessDevice(uint8_t a) {
  // The scan resets the chain first, so a module can only answer at 0x08 here.
  if (a == MODULE_DEFAULT_ADDR) return "the first module on this side, waiting for its address: the connector works";
  if ((a >= 0x20 && a <= 0x27) || (a >= 0x38 && a <= 0x3F)) return "probably the LCD backpack";
  return "unknown";
}

// Puts every pin back to its normal job after the pin checks.
static void setNormalPinModes() {
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  for (Button &b : buttons) pinMode(b.pin, INPUT_PULLUP);
  pinMode(INT_LEFT, INPUT);
  pinMode(INT_RIGHT, INPUT);
  for (Side &s : sides) {
    pinMode(s.addrPin, OUTPUT);
    digitalWrite(s.addrPin, s.addrHigh ? HIGH : LOW);
  }
}

// ── 1. Pins: pull-ups, pins tied to GND, bridges between pins ──────────
void checkPins(bool withOled) {
  for (Side &s : sides) s.bus.end();       // hand SDA/SCL back to plain GPIO

  // a) Against the internal pull-downs (~45k): an external pull-up should still win.
  for (int i = 0; i < NPINS; i++) if (!skipPin(i, withOled)) pinMode(PINS[i].gpio, INPUT_PULLDOWN);
  delay(5);
  for (int i = 0; i < NPINS; i++) {
    pullMissing[i] = pulledHigh[i] = false;
    if (skipPin(i, withOled)) continue;
    bool high = digitalRead(PINS[i].gpio);
    if (PINS[i].kind == PULLED) pullMissing[i] = !high;
    if (PINS[i].kind == FLOAT)  pulledHigh[i]  = high;
  }

  // b) Against the internal pull-ups: anything still low is tied to GND (or a switch
  //    is held down, or the encoder rests where both its contacts are closed).
  for (int i = 0; i < NPINS; i++) if (!skipPin(i, withOled)) pinMode(PINS[i].gpio, INPUT_PULLUP);
  delay(5);
  for (int i = 0; i < NPINS; i++) tiedLow[i] = !skipPin(i, withOled) && !digitalRead(PINS[i].gpio);

  // c) Pull each pin low in turn: any other pin that follows it is bridged to it. A pin
  //    that's already low can't show a bridge, and one pulled high might be tied to
  //    3.3 V, so neither is driven.
  bridgeCount = 0;
  for (int i = 0; i < NPINS; i++) {
    if (skipPin(i, withOled) || tiedLow[i] || pulledHigh[i]) continue;
    pinMode(PINS[i].gpio, OUTPUT);
    digitalWrite(PINS[i].gpio, LOW);
    delay(1);
    for (int j = 0; j < NPINS; j++) {
      if (j == i || skipPin(j, withOled) || tiedLow[j]) continue;
      if (digitalRead(PINS[j].gpio)) continue;
      bool known = false;
      for (int k = 0; k < bridgeCount; k++)
        if ((bridgeA[k] == j && bridgeB[k] == i) || (bridgeA[k] == i && bridgeB[k] == j)) known = true;
      if (!known && bridgeCount < MAX_BRIDGES) { bridgeA[bridgeCount] = i; bridgeB[bridgeCount] = j; bridgeCount++; }
    }
    pinMode(PINS[i].gpio, INPUT_PULLUP);
    delay(2);                                // let it rise before the next pin goes low
  }
  lastCheckHadOled = withOled;
  setNormalPinModes();
}

// ── 2. Side connectors: reset the chain, enable its first module, scan ──
void scanSide(Side &s) {
  s.bus.end();
  pinMode(s.sda, INPUT);
  pinMode(s.scl, INPUT);
  delay(2);
  s.idleHigh = digitalRead(s.sda) && digitalRead(s.scl);
  s.nFound = 0;

  pinMode(s.addrPin, OUTPUT);
  digitalWrite(s.addrPin, LOW);  delay(10);  // every module forgets its address
  digitalWrite(s.addrPin, HIGH); delay(20);  // the first one answers at 0x08
  s.addrHigh = true;
  if (!s.idleHigh) return;                   // a stuck bus would only time out

  s.bus.begin(s.sda, s.scl, 100000);
  s.bus.setTimeOut(20);
  for (uint8_t a = 0x08; a < 0x78; a++) {
    s.bus.beginTransmission(a);
    if (s.bus.endTransmission() == 0 && s.nFound < sizeof(s.found)) s.found[s.nFound++] = a;
  }
}

void runAllChecks(bool withOled) {
  checkPins(withOled);
  for (Side &s : sides) scanSide(s);
}

// ── Report ──────────────────────────────────────────────────────────────
void printReport() {
  Serial.println();
  Serial.println("=== Cliqmod brain bring-up test ===");

  Serial.println("Pull-ups (I2C 4.7k, INT 10k):");
  bool allPulls = true;
  for (int i = 0; i < NPINS; i++) {
    if (PINS[i].kind != PULLED) continue;
    Serial.printf("  %-8s %s\n", PINS[i].name, pullMissing[i] ? "MISSING: no pull-up to 3.3 V" : "ok");
    if (pullMissing[i]) allPulls = false;
  }
  if (allPulls) Serial.println("  all present");

  Serial.println("Pins tied to GND:");
  bool anyLow = false;
  for (int i = 0; i < NPINS; i++) {
    if (!tiedLow[i]) continue;
    anyLow = true;
    const char *why = "a bridge to GND";
    if (PINS[i].gpio == ENC_CLK || PINS[i].gpio == ENC_DT)
      why = "the encoder may be resting with that contact closed: turn it one click and send r";
    else if (PINS[i].gpio == ENC_SW || PINS[i].gpio == BTN_LEFT || PINS[i].gpio == BTN_RIGHT)
      why = "held down during the check, or a bridge to GND";
    else if (PINS[i].gpio == ADDR_LEFT || PINS[i].gpio == ADDR_RIGHT)
      why = "a bridge to GND, or a module plugged in on that side (its ADDR input pulls down): "
            "unplug it and send r";
    Serial.printf("  %-8s reads low: %s\n", PINS[i].name, why);
  }
  if (!anyLow) Serial.println("  none");

  Serial.println("Pins pulled up that shouldn't be:");
  bool anyHigh = false;
  for (int i = 0; i < NPINS; i++) {
    if (!pulledHigh[i]) continue;
    anyHigh = true;
    Serial.printf("  %-8s reads high on its own: bridged to 3.3 V or to an I2C/INT line\n", PINS[i].name);
  }
  if (!anyHigh) Serial.println("  none");

  Serial.printf("Bridges between pins%s:\n",
                lastCheckHadOled ? "" : " (not the OLED's: they're only checked at power-up, so reset the board for those)");
  for (int k = 0; k < bridgeCount; k++)
    Serial.printf("  %s <-> %s (GPIO %d and %d)\n", PINS[bridgeA[k]].name, PINS[bridgeB[k]].name,
                  PINS[bridgeA[k]].gpio, PINS[bridgeB[k]].gpio);
  if (bridgeCount == 0) Serial.println("  none");

  for (Side &s : sides) {
    Serial.printf("%s connector: ", s.name);
    if (!s.idleHigh) {
      Serial.println("SDA or SCL is held low, so the bus can't run. Check for a bridge to GND, "
                     "or unplug the module and send r.");
      continue;
    }
    if (s.nFound == 0) {
      Serial.println("nothing answers (expected with nothing plugged in)");
      continue;
    }
    Serial.println();
    for (uint8_t k = 0; k < s.nFound; k++)
      Serial.printf("  0x%02X  %s\n", s.found[k], guessDevice(s.found[k]));
  }
  Serial.printf("INT: left %s, right %s (high when no module is calling for attention)\n",
                digitalRead(INT_LEFT) ? "high" : "LOW", digitalRead(INT_RIGHT) ? "high" : "LOW");
  Serial.printf("ADDR: left %s, right %s\n", sides[0].addrHigh ? "high" : "low", sides[1].addrHigh ? "high" : "low");
  Serial.println("Now turn the encoder one click at a time and press each button.");
  Serial.println("Commands: r = check again, a = toggle ADDR, i = state, h = help");
}

void printState() {
  Serial.printf("Encoder: count %ld, last turn %+d, rests seen:%s%s%s, skipped steps %lu\n",
                encCount, lastTurn, (restsSeen & 1) ? " 11" : "", (restsSeen & 2) ? " 00" : "",
                (restsSeen & 4) ? " other" : "", (unsigned long)encSkips);
  for (Button &b : buttons)
    Serial.printf("%s: %s, pressed %u times\n", b.name, b.state ? "down" : "up", b.presses);
  Serial.printf("INT: left %s, right %s\n", digitalRead(INT_LEFT) ? "high" : "LOW",
                digitalRead(INT_RIGHT) ? "high" : "LOW");
}

void printHelp() {
  Serial.println("r = run every check again, a = switch both ADDR pins low/high, i = state, h = help");
}

// ── Live inputs ─────────────────────────────────────────────────────────
void readEncoder() {
  uint8_t s = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  unsigned long now = millis();
  if (s != encState) {
    uint8_t idx = (encState << 2) | s;
    int8_t d = -QDEC[idx];
    if (d == 0) encSkips++;                    // both contacts changed at once
    encCount += d;
    encState = s;
    encLastChange = now;
    encMoving = true;
  } else if (encMoving && now - encLastChange > REST_MS) {
    encMoving = false;
    lastTurn = (int)(encCount - encAtRest);
    encAtRest = encCount;
    lastRest = s;
    restsSeen |= (s == 0b11) ? 1 : (s == 0b00) ? 2 : 4;
    Serial.printf("Encoder: %+d steps, now resting on %s (count %ld)\n", lastTurn, restName(s), encCount);
    if (s != 0b11 && !restWarned) {
      restWarned = true;
      if (s == 0b00)
        Serial.println("  It rests on 00 as well as 11: a half-step encoder. Set "
                       "ENC_STEPS_PER_DETENT to 2 in Brain.ino (0.5.1 or later).");
      else
        Serial.printf("  It rested on %s, with one contact closed: no click should end there. "
                      "Check the CLK, DT and GND wires.\n", restName(s));
    }
#if USE_OLED
    screenDirty = true;
#endif
  }
}

void readButtons() {
  unsigned long now = millis();
  for (Button &b : buttons) {
    bool raw = digitalRead(b.pin) == LOW;
    if (raw != b.last) { b.t = now; b.last = raw; }
    if (now - b.t > DEBOUNCE_MS && raw != b.state) {
      b.state = raw;
      if (raw) b.presses++;
      Serial.printf("%s: %s (%u presses)\n", b.name, raw ? "down" : "up", b.presses);
#if USE_OLED
      screenDirty = true;
#endif
    }
  }
}

void readIntLines() {
  for (Side &s : sides) {
    bool v = digitalRead(s.intPin);
    if (v != s.intLevel) {
      s.intLevel = v;
      Serial.printf("INT %s: %s\n", s.name, v ? "high" : "LOW");
#if USE_OLED
      screenDirty = true;
#endif
    }
  }
}

// ── OLED screen ─────────────────────────────────────────────────────────
#if USE_OLED
void drawScreen() {
  char line[32];
  panel.clearBuffer();
  panel.drawFrame(0, 0, 128, 64);              // should touch all four edges of the glass
  panel.setFont(u8g2_font_6x10_tr);

  // 1. Encoder: count, last turn, the state it rests on
  snprintf(line, sizeof(line), "ENC %ld  %+d  %s", encCount, lastTurn, restName(lastRest));
  panel.drawStr(3, 10, line);

  // 2. Presses, with * while a switch is held
  snprintf(line, sizeof(line), "SW%u%s  L%u%s  R%u%s",
           buttons[0].presses, buttons[0].state ? "*" : "",
           buttons[1].presses, buttons[1].state ? "*" : "",
           buttons[2].presses, buttons[2].state ? "*" : "");
  panel.drawStr(3, 20, line);

  // 3. Pull-ups: the first one missing
  int missing = -1;
  for (int i = 0; i < NPINS && missing < 0; i++) if (pullMissing[i]) missing = i;
  if (missing < 0) snprintf(line, sizeof(line), "PULL-UPS ok");
  else             snprintf(line, sizeof(line), "NO PULL-UP %s", PINS[missing].name);
  panel.drawStr(3, 30, line);

  // 4. Bridges and pins tied to GND or 3.3 V: the first problem
  int low = -1, high = -1;
  for (int i = 0; i < NPINS; i++) { if (tiedLow[i] && low < 0) low = i; if (pulledHigh[i] && high < 0) high = i; }
  if (bridgeCount > 0)
    snprintf(line, sizeof(line), "BRIDGE GPIO %d-%d", PINS[bridgeA[0]].gpio, PINS[bridgeB[0]].gpio);
  else if (low >= 0)  snprintf(line, sizeof(line), "LOW %s", PINS[low].name);
  else if (high >= 0) snprintf(line, sizeof(line), "HIGH %s", PINS[high].name);
  else                snprintf(line, sizeof(line), "BRIDGES none");
  panel.drawStr(3, 40, line);

  // 5-6. Each side: what answers on the bus, and INT
  for (int k = 0; k < 2; k++) {
    Side &s = sides[k];
    char found[12];
    if (!s.idleHigh)        snprintf(found, sizeof(found), "STUCK");
    else if (s.nFound == 0) snprintf(found, sizeof(found), "--");
    else if (s.nFound == 1) snprintf(found, sizeof(found), "%02X", s.found[0]);
    else                    snprintf(found, sizeof(found), "%02X +%u", s.found[0], s.nFound - 1);
    snprintf(line, sizeof(line), "%-5s %-7s INT %c", k == 0 ? "LEFT" : "RIGHT", found, s.intLevel ? 'H' : 'L');
    panel.drawStr(3, 50 + 10 * k, line);
  }
  panel.sendBuffer();
}
#endif

// ── Setup and loop ──────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 2000) delay(10);

  // The OLED pins are checked once, before the display takes them over.
  runAllChecks(true);

#if USE_OLED
  // Start SPI on the OLED's own pins first: U8g2 would otherwise start it on the S3's
  // default SPI pins, which are the module I2C buses here (see Brain.ino).
  SPI.begin(OLED_SCK, -1, OLED_MOSI, -1);
  if (!panel.begin()) Serial.println("OLED: U8g2 couldn't start the display");
  panel.setContrast(0xCF);
#endif

  encState = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  lastRest = encState;
  for (Side &s : sides) s.intLevel = digitalRead(s.intPin);
  for (Button &b : buttons) b.last = b.state = digitalRead(b.pin) == LOW;
  printReport();
}

void loop() {
  readEncoder();
  readButtons();
  readIntLines();

  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'r' || c == 'R') {
      runAllChecks(false);                     // the OLED's pins stay with the display
      encState = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
      printReport();
    } else if (c == 'a' || c == 'A') {
      bool high = !sides[0].addrHigh;
      for (Side &s : sides) { s.addrHigh = high; digitalWrite(s.addrPin, high ? HIGH : LOW); }
      Serial.printf("ADDR: both %s (%s at the connector pads)\n", high ? "high" : "low", high ? "3.3 V" : "0 V");
    } else if (c == 'i' || c == 'I') {
      printState();
    } else if (c == 'h' || c == 'H' || c == '?') {
      printHelp();
    }
#if USE_OLED
    screenDirty = true;
#endif
  }

#if USE_OLED
  // Redraw on a change, at most 20 times a second, so the encoder isn't missed.
  if (screenDirty && millis() - lastDraw > 50) {
    screenDirty = false;
    lastDraw = millis();
    drawScreen();
  }
#endif
}
