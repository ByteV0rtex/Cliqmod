// ============================================================
//  CLIQMOD — module bus v0.1.0
// ============================================================
//  The bus half of every Cliqmod module: the I2C target, the event queue, the shared INT
//  line and the ADDR daisy chain, including working out which face the brain is on.
//  Ported from the Pico 2 simulator (Pico/Pico.ino), cut down to one module per board.
//
//  Fader/ModuleBus.h and Buttons/ModuleBus.h must stay IDENTICAL. The Arduino IDE can't
//  share a file between two sketch folders, so each sketch carries its own copy: change
//  one, then copy it over the other.
//
//  How a sketch uses it:
//    #include "ModuleBus.h"      from the .ino only
//    setup():  busBegin(MODULE_KNOB_SLIDER, "Knob+Slider", "Knob+Slider module v0.1.0");
//    loop():   busUpdate();      first thing, every time round
//              queueEvent(...)   for each control change
//    and it defines moduleHelp(), moduleStatus() and moduleCommand() for its own serial
//    commands (see the bottom of this file).
//
//  The brain's side of the bus: Brain/Brain.ino (addNextModule, pollModuleData).
// ============================================================

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "hardware/gpio.h"

// ── Bus pins: the same on every module, all on the RP2040-Zero's right-hand edge ──
#define PIN_SDA      4   // I2C0 SDA
#define PIN_SCL      5   // I2C0 SCL
#define PIN_INT      6   // open-drain: only ever pulled low, never driven high
#define PIN_ADDR_L   7   // ADDR on the left face (pad side)
#define PIN_ADDR_R   8   // ADDR on the right face (pin side)

// ── Protocol (must match Brain/Brain.ino and Pico/Pico.ino) ──
#define MODULE_DEFAULT_ADDR 0x08
#define REG_EVENT           0x00   // read 4 bytes: type, controlId, delta, value
#define REG_TYPE            0x01   // read 1 byte
#define REG_LABEL           0x02   // read 15 bytes of ASCII (zero padded)
#define CMD_SET_ADDR        0xA0   // write [0xA0, newAddress], only obeyed while at 0x08
#define LABEL_LEN           15

#define MODULE_KNOB_SLIDER  0x01
#define MODULE_BUTTONS      0x02

#define EVT_ENC_TURN        0x01   // delta = signed steps, + = clockwise
#define EVT_ENC_CLICK       0x02
#define EVT_ENC_HOLD_TURN   0x03   // turned while the knob is pushed in
#define EVT_FADER           0x04   // value = 0..255
#define EVT_BUTTON          0x05   // press only

#define ADDR_SETTLE_US      1000   // an ADDR level must hold this long to count
                                   // (the brain holds each level for 5 ms)

struct Event {
  uint8_t type;
  uint8_t ctrl;
  int8_t  delta;
  uint8_t value;
};

#define QUEUE_LEN  32               // power of two; holds QUEUE_LEN - 1 events
#define QUEUE_MASK (QUEUE_LEN - 1)

enum BusState : uint8_t {
  BUS_DISABLED,    // no enable from upstream: no brain, or the brain is resetting the chain
  BUS_WAITING,     // enabled, no address yet: answers at 0x08
  BUS_ADDRESSED    // has its own address and has enabled the next module
};

struct Bus {
  uint8_t           type = 0;
  const char       *label = "";
  const char       *banner = "";
  volatile BusState state = BUS_DISABLED;
  uint8_t           address = 0;          // 0 while the I2C target is off
  volatile uint8_t  reg = REG_EVENT;      // register the next read returns
  volatile uint8_t  pendingAddr = 0;      // set by SET_ADDR in the I2C interrupt, applied in loop()

  Event             q[QUEUE_LEN];         // events waiting for the brain
  volatile uint8_t  head = 0;             // next free slot   (loop only)
  volatile uint8_t  tail = 0;             // next to hand out (interrupt only)

  volatile uint32_t reads = 0;            // events the brain has collected
  volatile uint8_t  lastType = 0, lastCtrl = 0, lastValue = 0;
  volatile int8_t   lastDelta = 0;
  uint32_t          readsLogged = 0;

  // Which face the brain is on. Both ADDR pins start as inputs with pull-downs; the one
  // that goes high first is upstream, and the other one becomes the next module's enable.
  int8_t            upPin = -1, downPin = -1;
  int8_t            faceCandidate = -1;
  uint32_t          faceSince = 0;
  bool              upLevel = false, upRaw = false;
  uint32_t          upChangedAt = 0;
};

Bus  bus;
bool busLog = true;       // print every control change and every brain read (`log` toggles)

// The sketch's own serial commands (defined in the .ino)
void moduleHelp();                                          // print its commands
void moduleStatus();                                        // its part of `s`
bool moduleCommand(const char *cmd, int n, int a, int b);   // true if it handled `cmd`

// ============================================================
//  QUEUE AND INT
// ============================================================

uint8_t queueCount() { return (uint8_t)(bus.head - bus.tail) & QUEUE_MASK; }

// INT is one shared open-drain line: low while any module on the chain has events waiting.
// The pin's output latch is always 0, so switching it to output pulls the line low and
// switching it back to input lets the brain's pull-up take it high.
void updateInt() {
  gpio_set_dir(PIN_INT, bus.state == BUS_ADDRESSED && queueCount() > 0);   // atomic
}

void clearQueue() {
  noInterrupts();
  bus.tail = bus.head;
  updateInt();
  interrupts();
}

// Queue an event for the brain. Returns false if it wasn't queued: not on a brain yet, or
// the queue is full. Call from loop() only.
bool queueEvent(uint8_t type, uint8_t ctrl, int delta, uint8_t value) {
  if (bus.state != BUS_ADDRESSED) return false;
  bool queued = true;
  noInterrupts();
  uint8_t n = queueCount();
  Event *last = n ? &bus.q[(bus.head - 1) & QUEUE_MASK] : nullptr;
  Event *sameFader = nullptr;
  if (type == EVT_FADER)
    for (uint8_t i = 0; i < n; i++) {
      Event &e = bus.q[(bus.tail + i) & QUEUE_MASK];
      if (e.type == EVT_FADER && e.ctrl == ctrl) sameFader = &e;
    }

  if (last && last->type == type && last->ctrl == ctrl &&
      (type == EVT_ENC_TURN || type == EVT_ENC_HOLD_TURN) &&
      abs(last->delta + delta) <= 127) {
    last->delta += delta;                            // merge with the turn still waiting
    if (last->delta == 0) bus.head = (bus.head - 1) & QUEUE_MASK;   // turned back: nothing left
  } else if (sameFader) {
    sameFader->value = value;                        // only the newest fader position matters
  } else if (n < QUEUE_LEN - 1) {
    bus.q[bus.head] = { type, ctrl, (int8_t)constrain(delta, -127, 127), value };
    bus.head = (bus.head + 1) & QUEUE_MASK;
  } else {
    queued = false;
  }
  updateInt();
  interrupts();
  return queued;
}

// Why the last queueEvent() returned false, for log lines.
const char *notSentReason() {
  return bus.state != BUS_ADDRESSED ? "  (not on a brain: not sent)"
                                    : "  (queue full: is the brain reading INT?)";
}

// ============================================================
//  I2C TARGET (callbacks run inside the I2C interrupt)
// ============================================================

void busOnReceive(int) {
  if (!Wire.available()) return;       // a bare address probe (ping) carries no data
  uint8_t first = Wire.read();
  if (first == CMD_SET_ADDR) {
    if (Wire.available()) {
      uint8_t a = Wire.read();
      // Only obeyed while still at 0x08. loop() moves the target to the new address; the
      // brain gives it 2 ms before checking.
      if (bus.state == BUS_WAITING && a > MODULE_DEFAULT_ADDR && a < 0x78) bus.pendingAddr = a;
    }
  } else {
    bus.reg = first;
  }
  while (Wire.available()) Wire.read();   // ignore anything extra
}

void busOnRequest() {
  // The brain reads with "write register, repeated START, read". arduino-pico (checked
  // against 6.4.0) services the read request BEFORE it reports the repeated START, so the
  // register byte is usually still waiting in Wire's buffer here. Pick it up now.
  while (Wire.available()) bus.reg = Wire.read();

  // Always send exactly the number of bytes the brain asks for. Leftover bytes would sit
  // in the TX FIFO and come out at the start of the next read.
  switch (bus.reg) {
    case REG_EVENT: {
      Event e = {0, 0, 0, 0};                    // type 0 = "nothing new"
      if (queueCount() > 0) {
        e = bus.q[bus.tail];
        bus.tail = (bus.tail + 1) & QUEUE_MASK;
        bus.lastType = e.type;  bus.lastCtrl = e.ctrl;
        bus.lastDelta = e.delta; bus.lastValue = e.value;
        bus.reads++;
      }
      uint8_t out[4] = { e.type, e.ctrl, (uint8_t)e.delta, e.value };
      Wire.write(out, 4);
      updateInt();                               // release INT once the queue is empty
      break;
    }
    case REG_TYPE:
      Wire.write(bus.type);
      break;
    case REG_LABEL: {
      uint8_t out[LABEL_LEN] = {0};              // zero padding: the brain drops non-printables
      strncpy((char *)out, bus.label, LABEL_LEN);
      Wire.write(out, LABEL_LEN);
      break;
    }
    default:
      Wire.write((uint8_t)0);
      break;
  }
  bus.reg = REG_EVENT;
}

void startTarget(uint8_t addr) {
  if (bus.address) Wire.end();
  Wire.setSDA(PIN_SDA);
  Wire.setSCL(PIN_SCL);
  Wire.begin(addr);                    // I2C target (slave) at `addr`
  Wire.onReceive(busOnReceive);
  Wire.onRequest(busOnRequest);
  bus.address = addr;
}

void stopTarget() {
  if (bus.address) Wire.end();
  bus.address = 0;
}

// ============================================================
//  STATE AND THE ADDR CHAIN (loop() only)
// ============================================================

const char *busStateName(BusState s) {
  switch (s) {
    case BUS_DISABLED:  return "disabled (no enable from upstream)";
    case BUS_WAITING:   return "waiting at 0x08 for an address";
    case BUS_ADDRESSED: return "addressed";
  }
  return "?";
}

const char *faceName(int8_t pin) {
  return pin == PIN_ADDR_L ? "left (pad)" : pin == PIN_ADDR_R ? "right (pin)" : "?";
}

void setState(BusState s) {
  if (bus.state == s) return;
  bus.state = s;
  bus.pendingAddr = 0;
  bus.reg = REG_EVENT;
  if (s == BUS_DISABLED)      { stopTarget(); clearQueue(); }   // forgets its address
  else if (s == BUS_WAITING)  startTarget(MODULE_DEFAULT_ADDR);
  updateInt();
  if (s == BUS_ADDRESSED) Serial.printf("[bus] took address 0x%02X\n", bus.address);
  else                    Serial.printf("[bus] %s\n", busStateName(s));
}

// Let go of the downstream ADDR pin. It's driven low for a moment first, so the line really
// is low and the next module sees its enable drop at once. (On a Pico 2 used for testing,
// erratum E9 means a pull-down alone may not bring a pin back down from high.)
void forgetFaces() {
  if (bus.downPin >= 0) {
    gpio_put(bus.downPin, 0);
    delayMicroseconds(5);
    gpio_set_dir(bus.downPin, GPIO_IN);
  }
  bus.upPin = bus.downPin = -1;
  bus.faceCandidate = -1;
}

void updateAddr() {
  uint32_t now = micros();
  if (bus.upPin < 0) {
    // Upstream not known yet: whichever ADDR pin goes high (and stays high) is the brain's side.
    int8_t c = gpio_get(PIN_ADDR_L) ? PIN_ADDR_L : gpio_get(PIN_ADDR_R) ? PIN_ADDR_R : -1;
    if (c != bus.faceCandidate) { bus.faceCandidate = c; bus.faceSince = now; }
    if (c >= 0 && now - bus.faceSince >= ADDR_SETTLE_US) {
      bus.upPin   = c;
      bus.downPin = (c == PIN_ADDR_L) ? PIN_ADDR_R : PIN_ADDR_L;
      gpio_put(bus.downPin, 0);
      gpio_set_dir(bus.downPin, GPIO_OUT);       // the next module's enable: low for now
      bus.upLevel = bus.upRaw = true;
      bus.upChangedAt = now;
      Serial.printf("[bus] enable seen on the %s face (GP%d)\n", faceName(c), c);
    }
    return;
  }
  bool raw = gpio_get(bus.upPin);
  if (raw != bus.upRaw) { bus.upRaw = raw; bus.upChangedAt = now; }
  if (raw != bus.upLevel && now - bus.upChangedAt >= ADDR_SETTLE_US) bus.upLevel = raw;
}

// ============================================================
//  SERIAL: LOGGING AND COMMANDS
// ============================================================

const char *eventName(uint8_t t) {
  switch (t) {
    case EVT_ENC_TURN:      return "turn";
    case EVT_ENC_CLICK:     return "click";
    case EVT_ENC_HOLD_TURN: return "hold+turn";
    case EVT_FADER:         return "fader";
    case EVT_BUTTON:        return "button";
  }
  return "?";
}

// Prints what the brain collected since the last loop (never printed from the interrupt).
void logReads() {
  uint32_t r = bus.reads;
  if (r == bus.readsLogged) return;
  noInterrupts();
  Event e = { bus.lastType, bus.lastCtrl, bus.lastDelta, bus.lastValue };
  interrupts();
  uint32_t extra = r - bus.readsLogged - 1;
  bus.readsLogged = r;
  if (!busLog) return;
  Serial.printf("  brain read: %s ctrl=%u delta=%+d value=%u", eventName(e.type), e.ctrl,
                e.delta, e.value);
  if (extra) Serial.printf("  (+%lu more)", (unsigned long)extra);
  Serial.println();
}

void busHelp() {
  Serial.println("Commands (end each with Enter):");
  moduleHelp();
  Serial.println("  s                  status");
  Serial.println("  log                turn the control and brain-read log on/off");
  Serial.println("  help               this list");
}

void busStatus() {
  Serial.printf("Bus: %s", busStateName(bus.state));
  if (bus.state == BUS_ADDRESSED) Serial.printf(" 0x%02X", bus.address);
  Serial.printf("   type 0x%02X, label \"%s\"\n", bus.type, bus.label);
  if (bus.upPin < 0)
    Serial.printf("  upstream not found yet: ADDR left (GP%d) %s, right (GP%d) %s\n",
                  PIN_ADDR_L, gpio_get(PIN_ADDR_L) ? "high" : "low",
                  PIN_ADDR_R, gpio_get(PIN_ADDR_R) ? "high" : "low");
  else
    Serial.printf("  upstream: %s face, GP%d %s   downstream enable: GP%d %s\n",
                  faceName(bus.upPin), bus.upPin, bus.upLevel ? "high" : "LOW",
                  bus.downPin, gpio_get(bus.downPin) ? "high" : "low");
  Serial.printf("  INT %s   queued %u   read by the brain %lu   log %s\n",
                gpio_is_dir_out(PIN_INT) ? "LOW (events waiting)" : "released",
                queueCount(), (unsigned long)bus.reads, busLog ? "on" : "off");
}

void busCommand(char *line) {
  char cmd[12] = {0};
  int a = 0, b = 0;
  int n = sscanf(line, "%11s %d %d", cmd, &a, &b);
  if (n < 1) return;
  if (!strcmp(cmd, "help") || !strcmp(cmd, "?"))   { busHelp(); return; }
  if (!strcmp(cmd, "s") || !strcmp(cmd, "status")) { busStatus(); moduleStatus(); return; }
  if (!strcmp(cmd, "log")) {
    busLog = !busLog;
    Serial.printf("log %s\n", busLog ? "on" : "off");
    return;
  }
  if (moduleCommand(cmd, n, a, b)) return;
  Serial.printf("? '%s' - type help\n", line);
}

void busPollSerial() {
  // Print the banner whenever a serial monitor connects, so it's never missed.
  static bool     wasConnected = false;
  static uint32_t lastCheck = 0;
  if (millis() - lastCheck >= 50) {
    lastCheck = millis();
    bool connected = (bool)Serial;
    if (connected && !wasConnected) {
      Serial.printf("\nCliqmod %s\n", bus.banner);
      busHelp();
      busStatus();
    }
    wasConnected = connected;
  }

  static char    line[48];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      if (len) { line[len] = 0; busCommand(line); len = 0; }
    } else if (len < sizeof(line) - 1) {
      line[len++] = ch;
    }
  }
}

// ============================================================
//  STATUS LED COLOUR
// ============================================================
//  For the board's own RGB LED, as 0xRRGGBB at full scale (the sketch dims it):
//    first 0.9 s       red, green, blue: a colour-order test (see STATUS_LED_ORDER)
//    red blip every 2s disabled: no enable from upstream
//    yellow blink      waiting at 0x08 for an address
//    green             addressed; flashes blue each time the brain collects an event

uint32_t busStatusColor() {
  uint32_t t = millis();
  if (t < 900) return t < 300 ? 0xFF0000 : t < 600 ? 0x00FF00 : 0x0000FF;
  switch (bus.state) {
    case BUS_DISABLED: return (t % 2000) < 80 ? 0xFF0000 : 0;
    case BUS_WAITING:  return (t % 200) < 100 ? 0xFFA000 : 0;
    case BUS_ADDRESSED: {
      static uint32_t lastReads = 0, flashUntil = 0;
      uint32_t r = bus.reads;
      if (r != lastReads) { lastReads = r; flashUntil = t + 60; }
      return (int32_t)(t - flashUntil) < 0 ? 0x0040FF : 0x00FF00;
    }
  }
  return 0;
}

// ============================================================
//  SETUP / LOOP
// ============================================================

void busBegin(uint8_t type, const char *label, const char *banner) {
  bus.type   = type;
  bus.label  = label;
  bus.banner = banner;

  gpio_init(PIN_INT);                  // SIO input, output latch 0: released
  gpio_disable_pulls(PIN_INT);         // the pull-up lives in the brain
  gpio_put(PIN_INT, 0);

  const uint8_t addrPins[2] = {PIN_ADDR_L, PIN_ADDR_R};
  for (uint8_t p : addrPins) {
    gpio_init(p);                      // input, output latch 0
    gpio_pull_down(p);                 // unconnected = no enable
  }
  Serial.begin(115200);
}

// Call first thing in every loop(). A pending SET_ADDR must be applied within 2 ms.
void busUpdate() {
  updateAddr();

  uint8_t pa = bus.pendingAddr;
  if (pa && bus.state == BUS_WAITING) {
    bus.pendingAddr = 0;
    startTarget(pa);
    setState(BUS_ADDRESSED);
  }

  bool enabled = bus.upPin >= 0 && bus.upLevel;
  if (!enabled) {
    setState(BUS_DISABLED);              // reset: forget the address
    if (bus.upPin >= 0) forgetFaces();   // and which face was upstream
  } else if (bus.state == BUS_DISABLED) {
    setState(BUS_WAITING);
  }

  // The next module is enabled once this one has its address.
  if (bus.downPin >= 0) gpio_put(bus.downPin, bus.state == BUS_ADDRESSED);

  logReads();
  busPollSerial();
}
