// ============================================================
//  CLIQMOD — Knob + Slider module v0.1.0
// ============================================================
//  Firmware for the Knob + Slider module: a Waveshare RP2040-Zero with two EC11 encoders
//  (with push switch) and two slide pots, on the Cliqmod module bus.
//
//    Encoder 1/2 turn            → 0x01 turn       ctrl 0/1   delta = steps, + = clockwise
//    Encoder 1/2 turn, pushed in → 0x03 hold+turn  ctrl 0/1
//    Encoder 1/2 click           → 0x02 click      ctrl 0/1   on release, if not turned
//    Fader 1/2                   → 0x04 fader      ctrl 0/1   value 0-255
//
//  Spec, wiring and test plan: README.md next to this file.
//  Bus side (addressing, queue, INT, serial commands): ModuleBus.h, shared with Buttons.
//
//  Board / IDE
//    Core:    "Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III
//    Board:   Waveshare RP2040 Zero
//    Library: Adafruit NeoPixel (Library Manager)
//    Serial monitor: 115200 baud, line ending "Newline". Type `help`.
//
//  Pins: only the two long edges, so it sits on a breadboard (bottom-edge GP9-GP13 unused)
//    right edge  GP0 Enc1 A    GP1 Enc1 B    GP2 Enc1 switch   GP3 LED strip data
//                GP4 SDA       GP5 SCL       GP6 INT           GP7 ADDR left   GP8 ADDR right
//    left edge   GP29 spare    GP28 Enc2 switch                GP27 Fader 2    GP26 Fader 1
//                GP15 Enc2 B   GP14 Enc2 A
//    GP16        the board's own RGB LED (status)
//  Encoder commons and switch legs go to GND (internal pull-ups). Fader ends go to 3V3
//  and GND; the wiper goes to its ADC pin.
// ============================================================

#include <Adafruit_NeoPixel.h>
#include "ModuleBus.h"

// ── Settings ─────────────────────────────────────────────────
#define MODULE_LABEL         "Knob+Slider"  // up to 15 characters; the brain shows it
#define FADERS_WIRED         2     // faders actually connected (0-2). An unconnected ADC
                                   // pin floats and would spray random fader events.
#define ENC_STEPS_PER_DETENT 4     // 4 for most EC11s (20 detents / 20 pulses);
                                   // 2 for 30 detents / 15 pulses
#define ENC1_REVERSE         0     // 1 if clockwise counts as negative (or swap A and B)
#define ENC2_REVERSE         0
#define FADER_REVERSE        0     // 1 if the faders read 255 at the bottom
#define FADER_MIN_RAW        40    // raw ADC (0-4095) at or below this counts as 0
#define FADER_MAX_RAW        4055  // and at or above this as 255, so both ends are reachable
#define STATUS_LED_ORDER     NEO_GRB   // NEO_RGB if the boot test shows green first
#define STATUS_BRIGHTNESS    24        // 0-255; the on-board LED is very bright
#define USE_LED_STRIP        0     // 1 once a WS2812B strip is on GP3 (see README)
#define STRIP_LEDS_PER_FADER 8     // a bar beside each fader: fader 1's, then fader 2's
#define STRIP_EDGE_LEDS      0     // edge glow after the bars
#define STRIP_BRIGHTNESS     48

// ── Pins ─────────────────────────────────────────────────────
#define PIN_LED_DATA   3
#define PIN_STATUS_LED 16
#define PIN_ENC1_A     0
#define PIN_ENC1_B     1
#define PIN_ENC1_SW    2
#define PIN_ENC2_A     14
#define PIN_ENC2_B     15
#define PIN_ENC2_SW    28
#define PIN_FADER1     26   // ADC0
#define PIN_FADER2     27   // ADC1

#if FADERS_WIRED < 0 || FADERS_WIRED > 2
#error "FADERS_WIRED must be 0, 1 or 2"
#endif

// ── Timing ───────────────────────────────────────────────────
#define DEBOUNCE_MS     20
#define FADER_PERIOD_MS 5
#define LED_PERIOD_MS   20

// ============================================================
//  ENCODERS
// ============================================================

struct Encoder {
  uint8_t  pinA, pinB, pinSw;
  bool     reverse;
  uint8_t  prev;              // last A/B state (A in bit 1)
  int      accum;             // quadrature steps since the last detent
  bool     swDown, swRaw;
  uint32_t swChangedAt;
  bool     turnedWhileDown;
};

Encoder enc[2];

// +1 / -1 for each valid quadrature transition, 0 for none or an invalid jump.
const int8_t QDEC[16] = { 0, -1, 1, 0,  1, 0, 0, -1,  -1, 0, 0, 1,  0, 1, -1, 0 };

void setupEncoder(Encoder &e, uint8_t a, uint8_t b, uint8_t sw, bool reverse) {
  e = {};
  e.pinA = a; e.pinB = b; e.pinSw = sw; e.reverse = reverse;
  pinMode(a, INPUT_PULLUP);
  pinMode(b, INPUT_PULLUP);
  pinMode(sw, INPUT_PULLUP);
  e.prev = (digitalRead(a) << 1) | digitalRead(b);
}

// Counts quadrature steps, but only turns them into detent steps when the encoder comes
// to rest (A and B both open = 0b11; with 2 steps per detent, 0b00 is a rest too). Contact
// bounce cancels out on the way, and the count can't drift out of line with the detents.
void pollEncoder(uint8_t i) {
  Encoder &e = enc[i];
  uint8_t ab = (digitalRead(e.pinA) << 1) | digitalRead(e.pinB);
  if (ab != e.prev) {
    e.accum += QDEC[(e.prev << 2) | ab];
    e.prev = ab;
    bool atRest = (ab == 0b11) || (ENC_STEPS_PER_DETENT == 2 && ab == 0b00);
    if (atRest) {
      const int half = ENC_STEPS_PER_DETENT / 2;
      int steps = e.accum >= 0 ?  (e.accum + half) / ENC_STEPS_PER_DETENT
                               : -((-e.accum + half) / ENC_STEPS_PER_DETENT);
      e.accum = 0;
      if (e.reverse) steps = -steps;
      if (steps) {
        if (e.swDown) e.turnedWhileDown = true;
        uint8_t type = e.swDown ? EVT_ENC_HOLD_TURN : EVT_ENC_TURN;
        bool ok = queueEvent(type, i, steps, 0);
        if (busLog) Serial.printf("Enc%u %s %+d%s\n", i + 1, eventName(type), steps,
                                  ok ? "" : notSentReason());
      }
    }
  }

  // Switch: a click is sent on release, and only if the knob wasn't turned while pushed
  // (that was a hold+turn instead).
  bool raw = digitalRead(e.pinSw) == LOW;
  uint32_t now = millis();
  if (raw != e.swRaw) { e.swRaw = raw; e.swChangedAt = now; }
  if (raw != e.swDown && now - e.swChangedAt >= DEBOUNCE_MS) {
    e.swDown = raw;
    if (e.swDown) {
      e.turnedWhileDown = false;
    } else if (!e.turnedWhileDown) {
      bool ok = queueEvent(EVT_ENC_CLICK, i, 0, 1);
      if (busLog) Serial.printf("Enc%u click%s\n", i + 1, ok ? "" : notSentReason());
    }
  }
}

// ============================================================
//  FADERS
// ============================================================

struct Fader {
  uint8_t pin;
  int     raw;        // latest raw reading, 0-4095 (for `s`)
  int     filtered;   // smoothed raw value, -1 before the first reading
  int     sent;       // last value queued, 0-255, -1 before the first reading
};

Fader faders[2] = { {PIN_FADER1, 0, -1, -1}, {PIN_FADER2, 0, -1, -1} };
uint32_t lastFaderRead = 0;
bool faderMoved = false;      // for the LED strip

int faderValue(int filtered) {
  int v = map(constrain(filtered, FADER_MIN_RAW, FADER_MAX_RAW),
              FADER_MIN_RAW, FADER_MAX_RAW, 0, 255);
  return FADER_REVERSE ? 255 - v : v;
}

void pollFaders() {
  if (millis() - lastFaderRead < FADER_PERIOD_MS) return;
  lastFaderRead = millis();
  for (uint8_t i = 0; i < FADERS_WIRED; i++) {
    Fader &f = faders[i];
    int sum = 0;
    for (int k = 0; k < 4; k++) sum += analogRead(f.pin);
    f.raw = sum / 4;
    f.filtered = (f.filtered < 0) ? f.raw : (f.filtered * 3 + f.raw) / 4;
    int v = faderValue(f.filtered);
    if (f.sent < 0) { f.sent = v; faderMoved = true; continue; }   // first reading: just note it
    // Hysteresis of 2 steps against noise, but always let the ends through.
    if (abs(v - f.sent) >= 2 || (v != f.sent && (v == 0 || v == 255))) {
      f.sent = v;
      faderMoved = true;
      bool ok = queueEvent(EVT_FADER, i, 0, v);
      if (busLog) Serial.printf("Fader%u %u%s\n", i + 1, v, ok ? "" : notSentReason());
    }
  }
}

// ============================================================
//  LEDS
// ============================================================

Adafruit_NeoPixel statusLed(1, PIN_STATUS_LED, STATUS_LED_ORDER + NEO_KHZ800);
#if USE_LED_STRIP
Adafruit_NeoPixel strip(STRIP_LEDS_PER_FADER * 2 + STRIP_EDGE_LEDS, PIN_LED_DATA,
                        NEO_GRB + NEO_KHZ800);
#endif

uint32_t lastLedUpdate = 0;
uint32_t statusShown = 0xFFFFFFFF;

uint32_t scaleColor(uint32_t c, uint8_t level) {
  uint8_t r = ((c >> 16) & 0xFF) * level / 255;
  uint8_t g = ((c >> 8) & 0xFF) * level / 255;
  uint8_t b = (c & 0xFF) * level / 255;
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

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
  static BusState stripState = BUS_DISABLED;
  static bool first = true;
  if (!faderMoved && !first && bus.state == stripState) return;
  faderMoved = false;
  first = false;
  stripState = bus.state;
  // Each fader's bar: LEDs below the fader's position full on, the top one partly on.
  for (uint8_t i = 0; i < 2; i++) {
    int level = (faders[i].sent < 0 ? 0 : faders[i].sent) * STRIP_LEDS_PER_FADER;   // 0..255*n
    for (int j = 0; j < STRIP_LEDS_PER_FADER; j++) {
      int b = constrain(level - j * 255, 0, 255);
      strip.setPixelColor(i * STRIP_LEDS_PER_FADER + j, scaleColor(0x00C8FF, b));
    }
  }
  // Edge glow: dim, and the colour says whether the module is on a brain.
  uint32_t edge = bus.state == BUS_ADDRESSED ? 0x6000FF : 0x200000;
  for (int j = 0; j < STRIP_EDGE_LEDS; j++)
    strip.setPixelColor(STRIP_LEDS_PER_FADER * 2 + j, edge);
  strip.show();
#endif
}

// ============================================================
//  SERIAL COMMANDS (the shared ones are in ModuleBus.h)
// ============================================================

void moduleHelp() {
  Serial.println("  t <enc> <steps>    pretend encoder turn, e.g. 't 1 3' or 't 2 -2'");
  Serial.println("  h <enc> <steps>    pretend turn while pushed (hold+turn)");
  Serial.println("  c <enc>            pretend click");
  Serial.println("  f <fader> <0-255>  pretend fader position, e.g. 'f 1 128'");
}

void moduleStatus() {
  for (uint8_t i = 0; i < 2; i++) {
    Encoder &e = enc[i];
    Serial.printf("  Enc%u   A %u  B %u  switch %s\n", i + 1, digitalRead(e.pinA),
                  digitalRead(e.pinB), e.swDown ? "DOWN" : "up");
  }
  for (uint8_t i = 0; i < 2; i++) {
    if (i < FADERS_WIRED)
      Serial.printf("  Fader%u raw %4d  value %d\n", i + 1, faders[i].raw, faders[i].sent);
    else
      Serial.printf("  Fader%u not wired (FADERS_WIRED is %d)\n", i + 1, FADERS_WIRED);
  }
}

bool moduleCommand(const char *cmd, int n, int a, int b) {
  bool ok;
  if ((!strcmp(cmd, "t") || !strcmp(cmd, "h")) && n == 3 && a >= 1 && a <= 2 &&
      b != 0 && b >= -127 && b <= 127) {
    ok = queueEvent(cmd[0] == 't' ? EVT_ENC_TURN : EVT_ENC_HOLD_TURN, a - 1, b, 0);
  } else if (!strcmp(cmd, "c") && n >= 2 && a >= 1 && a <= 2) {
    ok = queueEvent(EVT_ENC_CLICK, a - 1, 0, 1);
  } else if (!strcmp(cmd, "f") && n == 3 && a >= 1 && a <= 2 && b >= 0 && b <= 255) {
    ok = queueEvent(EVT_FADER, a - 1, 0, b);
  } else {
    return false;
  }
  Serial.println(ok ? "queued" : notSentReason() + 2);
  return true;
}

// ============================================================
//  SETUP / LOOP
// ============================================================

void setup() {
  busBegin(MODULE_KNOB_SLIDER, MODULE_LABEL, "Knob+Slider module v0.1.0");
  setupEncoder(enc[0], PIN_ENC1_A, PIN_ENC1_B, PIN_ENC1_SW, ENC1_REVERSE);
  setupEncoder(enc[1], PIN_ENC2_A, PIN_ENC2_B, PIN_ENC2_SW, ENC2_REVERSE);
  analogReadResolution(12);
  statusLed.begin();
  statusLed.setBrightness(STATUS_BRIGHTNESS);
#if USE_LED_STRIP
  strip.begin();
  strip.setBrightness(STRIP_BRIGHTNESS);
#endif
}

void loop() {
  busUpdate();          // first: a pending SET_ADDR must be applied within 2 ms
  pollEncoder(0);
  pollEncoder(1);
  pollFaders();
  updateLeds();
}
