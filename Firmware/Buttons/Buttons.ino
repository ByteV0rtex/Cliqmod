// ============================================================
//  CLIQMOD — Button Matrix module v0.1.0
// ============================================================
//  Firmware for the Button Matrix module: a Waveshare RP2040-Zero scanning a 4×4 key
//  matrix (one diode per switch), on the Cliqmod module bus.
//
//    Key at row r, column c (0-3) → 0x05 button, ctrl r*4 + c (0-15), value 1, on press only
//    The brain's web UI calls them Key1-Key16 (ctrl + 1).
//
//  Spec, wiring and test plan: README.md next to this file.
//  Bus side (addressing, queue, INT, serial commands): ModuleBus.h, shared with Fader.
//
//  Board / IDE
//    Core:    "Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III
//    Board:   Waveshare RP2040 Zero
//    Library: Adafruit NeoPixel (Library Manager)
//    Serial monitor: 115200 baud, line ending "Newline". Type `help`.
//
//  Pins: only the two long edges, so it sits on a breadboard (bottom-edge GP9-GP13 unused)
//    right edge  GP0 row 1     GP1 row 2     GP2 row 3     GP3 LED strip data
//                GP4 SDA       GP5 SCL       GP6 INT       GP7 ADDR left   GP8 ADDR right
//    left edge   GP29 spare    GP28 row 4    GP27 col 4    GP26 col 3
//                GP15 col 2    GP14 col 1
//    GP16        the board's own RGB LED (status)
//  Each switch goes from its column to its row through a diode, stripe (cathode) toward
//  the row. Rows are driven low one at a time; columns have pull-ups.
// ============================================================

#include <Adafruit_NeoPixel.h>
#include "ModuleBus.h"

// ── Settings ─────────────────────────────────────────────────
#define MODULE_LABEL      "Buttons"   // up to 15 characters; the brain shows it
#define STATUS_LED_ORDER  NEO_GRB     // NEO_RGB if the boot test shows green first
#define STATUS_BRIGHTNESS 24          // 0-255; the on-board LED is very bright
#define USE_LED_STRIP     0           // 1 once a WS2812B strip is on GP3 (see README)
#define STRIP_EDGE_LEDS   8           // edge-glow LEDs on the strip
#define STRIP_BRIGHTNESS  48

// ── Pins ─────────────────────────────────────────────────────
#define PIN_LED_DATA   3
#define PIN_STATUS_LED 16
#define ROWS 4
#define COLS 4
const uint8_t ROW_PINS[ROWS] = {0, 1, 2, 28};
const uint8_t COL_PINS[COLS] = {14, 15, 26, 27};

// ── Timing ───────────────────────────────────────────────────
#define SCAN_PERIOD_US 1000   // scan the whole matrix once per ms
#define ROW_SETTLE_US  10     // after selecting a row, before reading the columns
#define DEBOUNCE_MS    10     // a key must hold a new state this long to count
#define LED_PERIOD_MS  20
#define PRESS_FLASH_MS 80

// ============================================================
//  MATRIX
// ============================================================

struct Key {
  bool     down;        // debounced state
  bool     raw;         // last state read
  uint32_t changedAt;   // when `raw` last changed
};

Key keys[ROWS * COLS];
uint32_t lastScan = 0;
uint32_t lastPressAt = 0;   // for the LED strip flash
bool     pressedOnce = false;

void setupMatrix() {
  for (uint8_t p : ROW_PINS) {
    gpio_init(p);           // input, output latch 0: switching to output drives it low
    gpio_pull_up(p);        // idle rows don't float
  }
  for (uint8_t p : COL_PINS) {
    gpio_init(p);
    gpio_pull_up(p);
  }
}

void keyPressed(uint8_t k) {
  lastPressAt = millis();
  pressedOnce = true;
  bool ok = queueEvent(EVT_BUTTON, k, 0, 1);
  if (busLog) Serial.printf("Key%u (row %u, col %u) press%s\n", k + 1, k / COLS + 1,
                            k % COLS + 1, ok ? "" : notSentReason());
}

void scanMatrix() {
  uint32_t nowUs = micros();
  if (nowUs - lastScan < SCAN_PERIOD_US) return;
  lastScan = nowUs;
  uint32_t now = millis();

  for (uint8_t r = 0; r < ROWS; r++) {
    gpio_set_dir(ROW_PINS[r], GPIO_OUT);     // this row low
    delayMicroseconds(ROW_SETTLE_US);
    uint8_t cols = 0;
    for (uint8_t c = 0; c < COLS; c++)
      if (!gpio_get(COL_PINS[c])) cols |= 1 << c;
    gpio_set_dir(ROW_PINS[r], GPIO_IN);      // back to idle (pulled up)

    for (uint8_t c = 0; c < COLS; c++) {
      Key &k = keys[r * COLS + c];
      bool raw = cols & (1 << c);
      if (raw != k.raw) { k.raw = raw; k.changedAt = now; }
      if (raw != k.down && now - k.changedAt >= DEBOUNCE_MS) {
        k.down = raw;
        if (raw) keyPressed(r * COLS + c);   // press only: a release would fire the mapping twice
      }
    }
  }
}

// ============================================================
//  LEDS
// ============================================================

Adafruit_NeoPixel statusLed(1, PIN_STATUS_LED, STATUS_LED_ORDER + NEO_KHZ800);
#if USE_LED_STRIP
Adafruit_NeoPixel strip(STRIP_EDGE_LEDS, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
#endif

uint32_t lastLedUpdate = 0;
uint32_t statusShown = 0xFFFFFFFF;

void updateLeds() {
  if (millis() - lastLedUpdate < LED_PERIOD_MS) return;
  lastLedUpdate = millis();

  uint32_t c = busStatusColor();
  if (c != statusShown) {
    statusShown = c;
    statusLed.setPixelColor(0, c);
    statusLed.show();
  }

#if USE_LED_STRIP
  // Edge glow: dim, the colour says whether the module is on a brain; flashes on a key press.
  static uint32_t stripShown = 0xFFFFFFFF;
  uint32_t edge = bus.state == BUS_ADDRESSED ? 0x6000FF : 0x200000;
  if (pressedOnce && millis() - lastPressAt < PRESS_FLASH_MS) edge = 0xFFFFFF;
  if (edge != stripShown) {
    stripShown = edge;
    strip.fill(edge);
    strip.show();
  }
#endif
}

// ============================================================
//  SERIAL COMMANDS (the shared ones are in ModuleBus.h)
// ============================================================

void moduleHelp() {
  Serial.println("  k <key>            pretend key press, key 1-16 (Key1 = row 1 col 1)");
}

void moduleStatus() {
  Serial.println("  Keys (# = down):   col 1 2 3 4");
  for (uint8_t r = 0; r < ROWS; r++) {
    Serial.printf("    row %u (GP%-2u)        ", r + 1, ROW_PINS[r]);
    for (uint8_t c = 0; c < COLS; c++) Serial.print(keys[r * COLS + c].down ? " #" : " .");
    Serial.println();
  }
}

bool moduleCommand(const char *cmd, int n, int a, int) {
  if ((!strcmp(cmd, "k") || !strcmp(cmd, "b")) && n >= 2 && a >= 1 && a <= ROWS * COLS) {
    bool ok = queueEvent(EVT_BUTTON, a - 1, 0, 1);
    Serial.println(ok ? "queued" : notSentReason() + 2);
    return true;
  }
  return false;
}

// ============================================================
//  SETUP / LOOP
// ============================================================

void setup() {
  busBegin(MODULE_BUTTONS, MODULE_LABEL, "Button Matrix module v0.1.0");
  setupMatrix();
  statusLed.begin();
  statusLed.setBrightness(STATUS_BRIGHTNESS);
#if USE_LED_STRIP
  strip.begin();
  strip.setBrightness(STRIP_BRIGHTNESS);
#endif
}

void loop() {
  busUpdate();          // first: a pending SET_ADDR must be applied within 2 ms
  scanMatrix();
  updateLeds();
}
