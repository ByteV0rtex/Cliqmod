// ============================================================
//  CLIQMOD — Pico 2 module simulator v0.1.0
// ============================================================
//  Turns a Raspberry Pi Pico 2 into one or two pretend Cliqmod modules on a brain's
//  module bus. The brain can't tell them from real modules: they wait at the default
//  address, take the address the brain hands out, pass the enable on down the chain,
//  report their type and label, queue events and pull INT low while events are waiting.
//  That lets the whole brain side (enumeration, events, mappings, MIDI, hot-plug,
//  re-enumeration) be tested before any real module PCB exists.
//
//  Wiring, test plan and troubleshooting: README.md next to this file.
//
//  Virtual modules
//    M1  Knob+Slider (type 0x01), label "Pico K+S"
//          encoder 0 = the real encoder on GP10/GP11/GP12 (or serial commands)
//          encoder 1 = serial commands only
//          fader 0/1 = pots on GP26/GP27 if USE_FADER_POTS is 1 (or serial commands)
//    M2  Button Matrix (type 0x02), label "Pico Keys"  (only if SIM_MODULES is 2)
//          buttons 0-3 = tact switches on GP13/GP14/GP15/GP16 (or serial commands)
//    M2 sits after M1 on the chain: it only wakes up once M1 has its address, exactly
//    like a real second module plugged into the first one's far side.
//
//  Board / IDE
//    Core:   "Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III
//            Boards Manager URL:
//            https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
//    Board:  Raspberry Pi Pico 2
//    Serial monitor: 115200 baud, line ending "Newline". Type `help`.
//
//  Pins (physical pin number on the Pico 2 in brackets)
//    GP4  [6]   I2C0 SDA  — M1  → brain SDA (left bus: GPIO 10)
//    GP5  [7]   I2C0 SCL  — M1  → brain SCL (left bus: GPIO 11)
//    GP2  [4]   I2C1 SDA  — M2  → jumper to GP4 [6]   (only for SIM_MODULES 2)
//    GP3  [5]   I2C1 SCL  — M2  → jumper to GP5 [7]   (only for SIM_MODULES 2)
//    GP6  [9]   INT       → brain INT  (left: GPIO 16). Open-drain: only ever pulled low.
//    GP7  [10]  ADDR_IN   ← brain ADDR (left: GPIO 18)
//    GP8  [11]  ADDR_OUT  → optional, enables a real module chained after the Pico
//    GP10 [14]  encoder A     GP11 [15] encoder B     GP12 [16] encoder switch
//    GP13 [17]  button 0      GP14 [19] button 1      GP15 [20] button 2   GP16 [21] button 3
//    GP26 [31]  fader pot 0   GP27 [32] fader pot 1   (wiper; ends to 3V3 [36] and AGND [33])
//    GND  [38]  → brain GND. The encoder and buttons switch to any Pico GND (e.g. [13], [18]).
//    The Pico is powered from its own USB cable. Never connect it to the brain's 5 V.
// ============================================================

#include <Wire.h>
#include "hardware/gpio.h"

// ── Settings ─────────────────────────────────────────────────
#define SIM_MODULES      2   // 1 = only M1 (no jumpers needed); 2 = M1 + M2
#define USE_FADER_POTS   0   // 1 once pots are wired to GP26/GP27. Left at 0, a floating
                             // ADC pin would spray random fader events.
#define ENC_STEPS_PER_DETENT 4  // quadrature steps per click. 4 for most EC11s
                                // (20 detents / 20 pulses); 2 for 30-detent / 15-pulse.
#define ENC_REVERSE      0   // 1 if clockwise counts as negative (or swap the A/B wires)

#if SIM_MODULES < 1 || SIM_MODULES > 2
#error "SIM_MODULES must be 1 or 2"
#endif

// ── Pins ─────────────────────────────────────────────────────
#define PIN_M1_SDA   4
#define PIN_M1_SCL   5
#define PIN_M2_SDA   2
#define PIN_M2_SCL   3
#ifndef PIN_INT
#define PIN_INT      6   // build with -DPIN_INT=<gpio> to move it (e.g. around a bad joint)
#endif
#define PIN_ADDR_IN  7
#define PIN_ADDR_OUT 8
#define PIN_ENC_A    10
#define PIN_ENC_B    11
#define PIN_ENC_SW   12
#define PIN_POT0     26
#define PIN_POT1     27
const uint8_t BUTTON_PINS[4] = {13, 14, 15, 16};

// ── Module bus protocol (must match the brain firmware) ──────
#define MODULE_DEFAULT_ADDR 0x08
#define REG_EVENT           0x00   // read 4 bytes: type, controlId, delta, value
#define REG_TYPE            0x01   // read 1 byte
#define REG_LABEL           0x02   // read 15 bytes of ASCII (zero padded)
#define CMD_SET_ADDR        0xA0   // write [0xA0, newAddress], only obeyed while at 0x08
#define LABEL_LEN           15

#define MODULE_KNOB_SLIDER  0x01
#define MODULE_BUTTONS      0x02

#define EVT_ENC_TURN        0x01   // delta = signed steps
#define EVT_ENC_CLICK       0x02
#define EVT_ENC_HOLD_TURN   0x03   // turned while the knob is pushed in
#define EVT_FADER           0x04   // value = 0..255
#define EVT_BUTTON          0x05

// ── Timing ───────────────────────────────────────────────────
#define ADDR_SETTLE_US   1000   // ADDR_IN must hold a new level this long to count
                                // (the brain holds each level for 5 ms)
#define DEBOUNCE_MS      20
#define POT_PERIOD_MS    5
#define DEMO_PERIOD_MS   1200

// ============================================================
//  VIRTUAL MODULES
// ============================================================

struct Event {
  uint8_t type;
  uint8_t ctrl;
  int8_t  delta;
  uint8_t value;
};

#define QUEUE_LEN  16             // power of two
#define QUEUE_MASK (QUEUE_LEN - 1)

enum ModState : uint8_t {
  UNPLUGGED,   // `unplug` command: as if pulled off the chain
  DISABLED,    // plugged in, but the enable coming from upstream is low
  WAITING,     // enabled, no address yet: answers at 0x08
  ADDRESSED    // has its own address and has enabled the next module
};

struct SimModule {
  const char *name;
  uint8_t     type;
  const char *label;
  TwoWire    *wire;
  uint8_t     sdaPin, sclPin;

  ModState          state;
  uint8_t           address;        // 0 while the I2C target is off
  volatile uint8_t  reg;            // register the next read returns
  volatile uint8_t  pendingAddr;    // set by SET_ADDR in the I2C interrupt, applied in loop()

  Event             q[QUEUE_LEN];   // events waiting for the brain
  volatile uint8_t  head;           // next free slot   (written by loop only)
  volatile uint8_t  tail;           // next to hand out (written by the interrupt only)

  volatile uint32_t reads;          // events the brain has collected
  volatile uint32_t requests;       // every read the brain has made, of any register
  volatile uint8_t  lastReqReg;     // the register of the last one
  volatile Event    lastRead;
  uint32_t          readsLogged;
};

SimModule mods[SIM_MODULES];   // filled in by setupModules()

const char *stateName(ModState s) {
  switch (s) {
    case UNPLUGGED: return "unplugged";
    case DISABLED:  return "disabled (enable low)";
    case WAITING:   return "waiting at 0x08";
    case ADDRESSED: return "addressed";
  }
  return "?";
}

uint8_t queueCount(const SimModule &m) { return (uint8_t)(m.head - m.tail) & QUEUE_MASK; }

// INT is one shared open-drain line: low while ANY addressed module has events waiting.
// The pin's output latch is always 0, so switching it to output pulls the line low and
// switching it to input lets the brain's pull-up take it high. It is never driven high.
void updateInt() {
  bool any = false;
  for (auto &m : mods)
    if (m.state == ADDRESSED && queueCount(m) > 0) any = true;
  gpio_set_dir(PIN_INT, any);          // atomic, safe from loop() and the interrupt
}

// ── I2C target callbacks (run inside the I2C interrupt) ─────

void handleReceive(SimModule &m) {
  if (!m.wire->available()) return;    // a bare address probe (ping) carries no data
  uint8_t first = m.wire->read();
  if (first == CMD_SET_ADDR) {
    if (m.wire->available()) {
      uint8_t a = m.wire->read();
      // Only obeyed while still at 0x08, like a real module. loop() moves the target to
      // the new address; the brain gives it 2 ms before checking.
      if (m.state == WAITING && a > MODULE_DEFAULT_ADDR && a < 0x78) m.pendingAddr = a;
    }
  } else {
    m.reg = first;
  }
  while (m.wire->available()) m.wire->read();   // ignore anything extra
}

void handleRequest(SimModule &m) {
  // The brain reads with "write register, repeated START, read". arduino-pico (checked
  // against 6.4.0) services the read request BEFORE it reports the repeated START, so the
  // register byte is usually still waiting in Wire's buffer here and handleReceive only
  // sees it afterwards. Pick it up now; handleReceive then finds nothing left to read.
  while (m.wire->available()) m.reg = m.wire->read();
  m.requests++;
  m.lastReqReg = m.reg;

  // Always send exactly the number of bytes the brain asks for. Leftover bytes would sit
  // in the TX FIFO and come out at the start of the next read.
  switch (m.reg) {
    case REG_EVENT: {
      Event e = {0, 0, 0, 0};                    // type 0 = "nothing new"
      if (queueCount(m) > 0) {
        e = m.q[m.tail];
        m.tail = (m.tail + 1) & QUEUE_MASK;
        m.lastRead.type  = e.type;
        m.lastRead.ctrl  = e.ctrl;
        m.lastRead.delta = e.delta;
        m.lastRead.value = e.value;
        m.reads++;
      }
      uint8_t out[4] = { e.type, e.ctrl, (uint8_t)e.delta, e.value };
      m.wire->write(out, 4);
      updateInt();                               // release INT once the queues are empty
      break;
    }
    case REG_TYPE:
      m.wire->write(m.type);
      break;
    case REG_LABEL: {
      uint8_t out[LABEL_LEN] = {0};              // zero padding: the brain drops non-printables
      strncpy((char *)out, m.label, LABEL_LEN);
      m.wire->write(out, LABEL_LEN);
      break;
    }
    default:
      m.wire->write((uint8_t)0);
      break;
  }
  m.reg = REG_EVENT;
}

void m1Receive(int) { handleReceive(mods[0]); }
void m1Request()    { handleRequest(mods[0]); }
#if SIM_MODULES == 2
void m2Receive(int) { handleReceive(mods[1]); }
void m2Request()    { handleRequest(mods[1]); }
#endif

// ── Module state changes (loop() only) ──────────────────────

void startTarget(SimModule &m, uint8_t addr) {
  if (m.address) m.wire->end();
  m.wire->setSDA(m.sdaPin);
  m.wire->setSCL(m.sclPin);
  m.wire->begin(addr);                 // I2C target (slave) at `addr`
  if (&m == &mods[0]) { m.wire->onReceive(m1Receive); m.wire->onRequest(m1Request); }
#if SIM_MODULES == 2
  else                { m.wire->onReceive(m2Receive); m.wire->onRequest(m2Request); }
#endif
  m.address = addr;
}

void stopTarget(SimModule &m) {
  if (m.address) m.wire->end();
  m.address = 0;
}

void clearQueue(SimModule &m) {
  noInterrupts();
  m.tail = m.head;
  interrupts();
}

void setState(SimModule &m, ModState s) {
  if (m.state == s) return;
  m.state = s;
  m.pendingAddr = 0;
  m.reg = REG_EVENT;
  switch (s) {
    case UNPLUGGED:
    case DISABLED:  stopTarget(m); clearQueue(m);  break;   // forgets its address
    case WAITING:   startTarget(m, MODULE_DEFAULT_ADDR); break;
    case ADDRESSED: break;                                  // address already set
  }
  updateInt();
  if (s == ADDRESSED) Serial.printf("[%s] took address 0x%02X\n", m.name, m.address);
  else                Serial.printf("[%s] %s\n", m.name, stateName(s));
}

// The enable each module sees: M1's comes from the ADDR_IN pin, M2's from M1 (M1's
// downstream ADDR goes high once M1 has its address).
bool addrInLevel = false;
bool addrInRaw = false;
uint32_t addrInChangedAt = 0;

void updateAddrIn() {
  bool raw = digitalRead(PIN_ADDR_IN);
  uint32_t now = micros();
  if (raw != addrInRaw) { addrInRaw = raw; addrInChangedAt = now; }
  if (raw != addrInLevel && now - addrInChangedAt >= ADDR_SETTLE_US) addrInLevel = raw;
}

void updateModules() {
  for (int i = 0; i < SIM_MODULES; i++) {
    SimModule &m = mods[i];

    // A SET_ADDR arrived in the interrupt: move the target to its new address. This runs
    // first thing in loop(); the brain checks the new address 2 ms later.
    uint8_t pa = m.pendingAddr;
    if (pa && m.state == WAITING) {
      m.pendingAddr = 0;
      startTarget(m, pa);
      setState(m, ADDRESSED);
    }

    if (m.state == UNPLUGGED) continue;
    bool enabled = (i == 0) ? addrInLevel : (mods[i - 1].state == ADDRESSED);
    if (!enabled)                    setState(m, DISABLED);   // reset: forget the address
    else if (m.state == DISABLED)    setState(m, WAITING);
  }
  // A real module chained after the Pico is enabled once the last virtual one has its address.
  digitalWrite(PIN_ADDR_OUT, mods[SIM_MODULES - 1].state == ADDRESSED);
}

// ── Queuing events (loop() only) ────────────────────────────

void queueEvent(SimModule &m, uint8_t type, uint8_t ctrl, int delta, uint8_t value) {
  if (m.state != ADDRESSED) {
    Serial.printf("[%s] not on the brain yet (%s) - event dropped\n", m.name, stateName(m.state));
    return;
  }
  bool queued = true;
  noInterrupts();
  uint8_t n = queueCount(m);
  Event *last = n ? &m.q[(m.head - 1) & QUEUE_MASK] : nullptr;
  if (last && last->type == type && last->ctrl == ctrl &&
      (type == EVT_ENC_TURN || type == EVT_ENC_HOLD_TURN) &&
      abs(last->delta + delta) <= 127) {
    last->delta += delta;                        // merge with the turn still waiting
    if (last->delta == 0) m.head = (m.head - 1) & QUEUE_MASK;   // turned back: nothing left
  } else if (last && last->type == EVT_FADER && type == EVT_FADER && last->ctrl == ctrl) {
    last->value = value;                         // only the newest fader position matters
  } else if (n < QUEUE_LEN - 1) {
    m.q[m.head] = { type, ctrl, (int8_t)constrain(delta, -127, 127), value };
    m.head = (m.head + 1) & QUEUE_MASK;
  } else {
    queued = false;
  }
  interrupts();
  updateInt();
  if (!queued) Serial.printf("[%s] queue full - is the brain reading INT?\n", m.name);
}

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
  for (auto &m : mods) {
    uint32_t r = m.reads;
    if (r == m.readsLogged) continue;
    noInterrupts();
    Event e = { m.lastRead.type, m.lastRead.ctrl, m.lastRead.delta, m.lastRead.value };
    interrupts();
    uint32_t extra = r - m.readsLogged - 1;
    m.readsLogged = r;
    Serial.printf("[%s] brain read: %s ctrl=%u delta=%+d value=%u", m.name,
                  eventName(e.type), e.ctrl, e.delta, e.value);
    if (extra) Serial.printf("  (+%lu more)", (unsigned long)extra);
    Serial.println();
  }
}

// ============================================================
//  PHYSICAL CONTROLS
// ============================================================

// Encoder: count quadrature transitions, one step per ENC_STEPS_PER_DETENT. Contact bounce
// produces +1/-1 pairs that cancel out, so no extra debouncing is needed.
const int8_t QDEC[16] = { 0, -1, 1, 0,  1, 0, 0, -1,  -1, 0, 0, 1,  0, 1, -1, 0 };
uint8_t encPrev = 0;
int     encAccum = 0;

bool     swDown = false, swRaw = false;
uint32_t swChangedAt = 0;
bool     turnedWhileDown = false;

void pollEncoder() {
  uint8_t ab = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  if (ab != encPrev) {
    encAccum += QDEC[(encPrev << 2) | ab];
    encPrev = ab;
    int step = 0;
    if (encAccum >= ENC_STEPS_PER_DETENT)       { encAccum -= ENC_STEPS_PER_DETENT; step = 1; }
    else if (encAccum <= -ENC_STEPS_PER_DETENT) { encAccum += ENC_STEPS_PER_DETENT; step = -1; }
    if (ENC_REVERSE) step = -step;
    if (step) {
      if (swDown) turnedWhileDown = true;
      queueEvent(mods[0], swDown ? EVT_ENC_HOLD_TURN : EVT_ENC_TURN, 0, step, 0);
    }
  }

  // Switch: a click is sent on release, and only if the knob wasn't turned while pushed
  // (that was a hold+turn instead).
  bool raw = digitalRead(PIN_ENC_SW) == LOW;
  if (raw != swRaw) { swRaw = raw; swChangedAt = millis(); }
  if (raw != swDown && millis() - swChangedAt >= DEBOUNCE_MS) {
    swDown = raw;
    if (swDown) turnedWhileDown = false;
    else if (!turnedWhileDown) queueEvent(mods[0], EVT_ENC_CLICK, 0, 0, 1);
  }
}

#if SIM_MODULES == 2
bool     btnDown[4] = {false}, btnRaw[4] = {false};
uint32_t btnChangedAt[4] = {0};

void pollButtons() {
  for (int i = 0; i < 4; i++) {
    bool raw = digitalRead(BUTTON_PINS[i]) == LOW;
    if (raw != btnRaw[i]) { btnRaw[i] = raw; btnChangedAt[i] = millis(); }
    if (raw != btnDown[i] && millis() - btnChangedAt[i] >= DEBOUNCE_MS) {
      btnDown[i] = raw;
      if (raw) queueEvent(mods[1], EVT_BUTTON, i, 0, 1);   // press only, like the brain expects
    }
  }
}
#endif

#if USE_FADER_POTS
int potFiltered[2] = {-1, -1};
int potSent[2]     = {-1, -1};
uint32_t lastPotRead = 0;

void pollPots() {
  if (millis() - lastPotRead < POT_PERIOD_MS) return;
  lastPotRead = millis();
  const uint8_t pins[2] = {PIN_POT0, PIN_POT1};
  for (int i = 0; i < 2; i++) {
    int raw = analogRead(pins[i]);                         // 0..4095
    potFiltered[i] = (potFiltered[i] < 0) ? raw : (potFiltered[i] * 3 + raw) / 4;
    int v = constrain(potFiltered[i] / 16, 0, 255);
    // Hysteresis of 2 steps, but always let the ends through so 0 and 255 are reachable.
    if (potSent[i] < 0 || abs(v - potSent[i]) >= 2 ||
        (v != potSent[i] && (v == 0 || v == 255))) {
      potSent[i] = v;
      queueEvent(mods[0], EVT_FADER, i, 0, v);
    }
  }
}
#endif

// ============================================================
//  SERIAL COMMANDS
// ============================================================

void printHelp() {
  Serial.println("Commands (end each with Enter):");
  Serial.println("  t <enc> <steps>    M1 encoder turn, e.g. 't 0 3' or 't 1 -2'");
  Serial.println("  h <enc> <steps>    M1 encoder turn while pushed (hold+turn)");
  Serial.println("  c <enc>            M1 encoder click");
  Serial.println("  f <fader> <0-255>  M1 fader position, e.g. 'f 0 128'");
  if (SIM_MODULES == 2)
    Serial.println("  b <button>         M2 button press, button 0-3");
  Serial.println("  unplug <n>         pull module n off the chain (and every module after it)");
  Serial.println("  plug <n>           put module n back");
  Serial.println("  demo               start/stop a stream of test events on M1");
  Serial.println("  s                  status");
  Serial.println("  help               this list");
}

void printStatus() {
  Serial.printf("ADDR_IN %s   INT (GP%d) %s, pin reads %s   ADDR_OUT %s\n",
                addrInLevel ? "high" : "LOW", PIN_INT,
                gpio_is_dir_out(PIN_INT) ? "LOW (events waiting)" : "released",
                gpio_get(PIN_INT) ? "high" : "low",
                mods[SIM_MODULES - 1].state == ADDRESSED ? "high" : "low");
  for (auto &m : mods) {
    Serial.printf("[%s] %-9s type 0x%02X  %s", m.name, m.label, m.type, stateName(m.state));
    if (m.state == ADDRESSED) Serial.printf(" 0x%02X", m.address);
    Serial.printf("  queued %u  read %lu  requests %lu (last reg 0x%02X)\n", queueCount(m),
                  (unsigned long)m.reads, (unsigned long)m.requests, m.lastReqReg);
  }
}

bool demoOn = false;
uint32_t lastDemo = 0;
uint8_t demoStep = 0;

void runDemo() {
  if (!demoOn || millis() - lastDemo < DEMO_PERIOD_MS) return;
  lastDemo = millis();
  static const uint8_t faderSweep[] = {0, 64, 128, 192, 255};
  uint8_t step = demoStep % 5, round = demoStep / 5;
  demoStep++;
  switch (step) {
    case 0: Serial.println("[demo] turn +1");      queueEvent(mods[0], EVT_ENC_TURN, 0, 1, 0);      break;
    case 1: Serial.println("[demo] turn -1");      queueEvent(mods[0], EVT_ENC_TURN, 0, -1, 0);     break;
    case 2: Serial.println("[demo] click");        queueEvent(mods[0], EVT_ENC_CLICK, 0, 0, 1);     break;
    case 3: Serial.println("[demo] hold+turn +1"); queueEvent(mods[0], EVT_ENC_HOLD_TURN, 0, 1, 0); break;
    case 4: {
      uint8_t v = faderSweep[round % 5];
      Serial.printf("[demo] fader 0 -> %u\n", v);
      queueEvent(mods[0], EVT_FADER, 0, 0, v);
      break;
    }
  }
}

void runCommand(char *line) {
  char cmd[12] = {0};
  int a = 0, b = 0;
  int n = sscanf(line, "%11s %d %d", cmd, &a, &b);
  if (n < 1) return;

  if (!strcmp(cmd, "help") || !strcmp(cmd, "?")) { printHelp(); return; }
  if (!strcmp(cmd, "s") || !strcmp(cmd, "status")) { printStatus(); return; }
  if (!strcmp(cmd, "demo")) {
    demoOn = !demoOn;
    Serial.printf("demo %s\n", demoOn ? "on" : "off");
    return;
  }
  if ((!strcmp(cmd, "t") || !strcmp(cmd, "h")) && n == 3 && a >= 0 && a <= 1 &&
      b != 0 && b >= -127 && b <= 127) {
    queueEvent(mods[0], cmd[0] == 't' ? EVT_ENC_TURN : EVT_ENC_HOLD_TURN, a, b, 0);
    return;
  }
  if (!strcmp(cmd, "c") && n >= 2 && a >= 0 && a <= 1) {
    queueEvent(mods[0], EVT_ENC_CLICK, a, 0, 1);
    return;
  }
  if (!strcmp(cmd, "f") && n == 3 && a >= 0 && a <= 1 && b >= 0 && b <= 255) {
    queueEvent(mods[0], EVT_FADER, a, 0, b);
    return;
  }
#if SIM_MODULES == 2
  if (!strcmp(cmd, "b") && n >= 2 && a >= 0 && a <= 3) {
    queueEvent(mods[1], EVT_BUTTON, a, 0, 1);
    return;
  }
#endif
  if (!strcmp(cmd, "unplug") && n >= 2 && a >= 1 && a <= SIM_MODULES) {
    // Everything after the pulled module loses power with it.
    for (int i = SIM_MODULES - 1; i >= a - 1; i--) setState(mods[i], UNPLUGGED);
    return;
  }
  if (!strcmp(cmd, "plug") && n >= 2 && a >= 1 && a <= SIM_MODULES) {
    if (mods[a - 1].state == UNPLUGGED) setState(mods[a - 1], DISABLED);
    else Serial.printf("[M%d] is already plugged in\n", a);
    return;
  }
  Serial.printf("? '%s' - type help\n", line);
}

char lineBuf[48];
uint8_t lineLen = 0;

void pollSerial() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      if (lineLen) { lineBuf[lineLen] = 0; runCommand(lineBuf); lineLen = 0; }
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = ch;
    }
  }
}

// ============================================================
//  STATUS LED
// ============================================================
//  off             M1 unplugged
//  short blip / 2s plugged in, but ADDR_IN is low (no brain, or the brain is resetting)
//  fast blink      waiting at 0x08 for an address
//  on              addressed (it flickers off when the brain collects an event)

void updateLed() {
  uint32_t t = millis();
  bool on = false;
  switch (mods[0].state) {
    case UNPLUGGED: on = false; break;
    case DISABLED:  on = (t % 2000) < 60; break;
    case WAITING:   on = (t % 200) < 100; break;
    case ADDRESSED: {
      static uint32_t lastReads = 0, flickerUntil = 0;
      uint32_t r = 0;
      for (auto &m : mods) r += m.reads;
      if (r != lastReads) { lastReads = r; flickerUntil = t + 40; }
      on = (int32_t)(t - flickerUntil) >= 0;
      break;
    }
  }
  digitalWrite(LED_BUILTIN, on);
}

// ============================================================
//  SETUP / LOOP
// ============================================================

void setupModules() {
  mods[0].name = "M1"; mods[0].type = MODULE_KNOB_SLIDER; mods[0].label = "Pico K+S";
  mods[0].wire = &Wire;  mods[0].sdaPin = PIN_M1_SDA; mods[0].sclPin = PIN_M1_SCL;
#if SIM_MODULES == 2
  mods[1].name = "M2"; mods[1].type = MODULE_BUTTONS;     mods[1].label = "Pico Keys";
  mods[1].wire = &Wire1; mods[1].sdaPin = PIN_M2_SDA; mods[1].sclPin = PIN_M2_SCL;
#endif
  for (auto &m : mods) m.state = DISABLED;
}

void setup() {
  Serial.begin(115200);
  setupModules();

  gpio_init(PIN_INT);                // SIO input, output latch 0: released
  gpio_disable_pulls(PIN_INT);       // the pull-up lives in the brain
  gpio_put(PIN_INT, 0);

  pinMode(PIN_ADDR_IN, INPUT_PULLDOWN);   // unconnected = no enable
  pinMode(PIN_ADDR_OUT, OUTPUT);
  digitalWrite(PIN_ADDR_OUT, LOW);
  pinMode(LED_BUILTIN, OUTPUT);

  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  encPrev = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
#if SIM_MODULES == 2
  for (uint8_t p : BUTTON_PINS) pinMode(p, INPUT_PULLUP);
#endif
#if USE_FADER_POTS
  analogReadResolution(12);
#endif

  addrInRaw = addrInLevel = digitalRead(PIN_ADDR_IN);

  // Give the serial monitor a moment to attach so the banner isn't lost. Modules run
  // regardless; this only delays the first enumeration by up to 1.5 s.
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 1500) {}
  Serial.printf("\nCliqmod Pico module simulator v0.1.0 - %d virtual module%s\n",
                SIM_MODULES, SIM_MODULES == 1 ? "" : "s");
  printHelp();
}

void loop() {
  updateAddrIn();
  updateModules();     // first: a pending SET_ADDR must be applied within 2 ms
  pollEncoder();
#if SIM_MODULES == 2
  pollButtons();
#endif
#if USE_FADER_POTS
  pollPots();
#endif
  runDemo();
  pollSerial();
  logReads();
  updateLed();
}
