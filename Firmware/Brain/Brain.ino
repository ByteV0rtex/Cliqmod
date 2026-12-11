// ============================================================
//  CLIQMOD — Brain Module Firmware v0.5.1
//  ESP32-S3 DevKit C — Arduino IDE
// ============================================================
//
//  DISPLAY: set DISPLAY_KIND below to the display this brain has.
//    DISPLAY_LCD1602     1602A character LCD on an I2C backpack (default)
//    DISPLAY_SH1106_SPI  1.3" 128x64 OLED, 7-pin SPI module (the final brain's display).
//                        Dims after 1 minute without input and switches off after 10,
//                        so it doesn't burn in (SCREEN_DIM_MS / SCREEN_OFF_MS).
//
//  LIBRARIES (install via Library Manager):
//    - hd44780          by Bill Perry      (tested 1.3.2)   LCD build only
//    - U8g2             by oliver          (tested 2.36.19) OLED build only
//    - ArduinoJson      by Benoit Blanchon (v7.x — tested 7.4.3)
//    - ESP32 core       by Espressif       (v3.x — tested 3.3.7; includes WiFi,
//                                           WebServer, LittleFS, USB HID + MIDI)
//
//  BOARD SETTINGS:
//    Board:             ESP32S3 Dev Module
//    USB Mode:          USB-OTG (TinyUSB)
//    USB CDC On Boot:   Enabled
//    Upload Mode:       USB-OTG CDC (TinyUSB)   <- lets you re-flash over the native
//                                                  port without holding BOOT
//    Partition Scheme:  any scheme WITH a "spiffs" data partition, e.g.
//                       "Default 4MB with spiffs" or "Huge APP (3MB No OTA/1MB SPIFFS)".
//                       Profiles live in LittleFS on that partition — see the
//                       FLASH STORAGE section for why they can't live in NVS.
//    PSRAM:             not needed (leave Disabled, or "OPI PSRAM" on R8 boards)
//
// ============================================================
//  WIRING
// ============================================================
//
//  Pin choice notes (these were wrong before and could not work):
//    - GPIO 35/36/37 are wired to the OCTAL PSRAM inside ESP32-S3R8 / -WROOM-1-NxR8
//      chips (e.g. N16R8, N8R8, the common DevKitC-1 clones). They are physically
//      unavailable on those boards no matter what the PSRAM menu says.
//    - GPIO 38 drives the on-board RGB LED on DevKitC-1 v1.1 (GPIO 48 on v1.0).
//    - The ESP32-S3 has exactly TWO hardware I2C controllers (SOC_I2C_NUM = 2). The
//      old code asked for three (LCD on Wire + TwoWire(1) + TwoWire(2)); bus 2 does
//      not exist, so the right-hand chain could never initialise. The LCD now shares
//      the LEFT bus (it sits on the brain side of that port's buffer). In the
//      production build the SH1106 OLED should use SPI instead, which keeps both I2C
//      controllers dedicated to the module chains.
//
//  1602A LCD (I2C backpack PCF8574 / PCF8574A, address auto-detected)
//    VCC → 5V
//    GND → GND
//    SDA → GPIO 10  (shared with the left module bus)
//    SCL → GPIO 11  (shared with the left module bus)
//    !! The backpack needs 5V for LCD contrast, and its on-board 4.7k–10k pull-ups
//       then pull SDA/SCL to 5V. ESP32-S3 pins are NOT 5V tolerant (abs. max 3.6V),
//       and a PCF8574 at 5V needs VIH ≥ 3.5V, which a 3.3V pin can't provide. Put a
//       bidirectional level shifter (PCA9306 or BSS138 pair) between the 3.3V bus and
//       the backpack, or at minimum remove the backpack's pull-up resistors.
//
//  1.3" OLED, 7-pin SPI (SH1106), DISPLAY_SH1106_SPI only. Five neighbouring pins on
//  the DevKit's right-hand header; no level shifter needed.
//    GND → GND
//    VCC → 3.3V
//    D0  → GPIO 39  (SCK)
//    D1  → GPIO 40  (MOSI)
//    RES → GPIO 2
//    DC  → GPIO 42
//    CS  → GPIO 41
//
//  Rotary Encoder EC11
//    CLK → GPIO 4
//    DT  → GPIO 5
//    SW  → GPIO 6
//    VCC → 3.3V   (only if using a breakout with pull-ups; a bare EC11 just needs GND)
//    GND → GND
//
//  Left button  → GPIO 7  + GND
//  Right button → GPIO 15 + GND
//
//  Left module pogo pins
//    VCC 5V → 5V
//    GND    → GND
//    SDA    → GPIO 10  (+ 4.7k to 3.3V)
//    SCL    → GPIO 11  (+ 4.7k to 3.3V)
//    INT    → GPIO 16  (open-drain, shared by every module on this chain)
//    RGB    → not connected yet
//    ADDR   → GPIO 18  (daisy-chained through each module — see README)
//
//  Right module pogo pins
//    VCC 5V → 5V
//    GND    → GND
//    SDA    → GPIO 12  (+ 4.7k to 3.3V)
//    SCL    → GPIO 13  (+ 4.7k to 3.3V)
//    INT    → GPIO 17  (open-drain, shared by every module on this chain)
//    RGB    → not connected yet
//    ADDR   → GPIO 21  (daisy-chained through each module — see README)
//
//  USB-C: the port labelled "USB" (native USB, GPIO 19/20) carries HID keyboard +
//         USB-MIDI + the companion serial stream. The port labelled "UART" goes to
//         the USB-UART bridge and is only useful for flashing/logs. (Which one is
//         "upper"/"lower" depends on how you hold the board — go by the silkscreen.)
//
// ============================================================

// ── Display choice ───────────────────────────────────────────
#define DISPLAY_LCD1602    1
#define DISPLAY_SH1106_SPI 2
#ifndef DISPLAY_KIND
#define DISPLAY_KIND DISPLAY_LCD1602   // ← change to DISPLAY_SH1106_SPI for the OLED
#endif

#include <Wire.h>
#if DISPLAY_KIND == DISPLAY_LCD1602
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#elif DISPLAY_KIND == DISPLAY_SH1106_SPI
#include <SPI.h>
#include <U8g2lib.h>
#else
#error "DISPLAY_KIND must be DISPLAY_LCD1602 or DISPLAY_SH1106_SPI"
#endif
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBMIDI.h>
#include <esp_random.h>
#include <bootloader_random.h>
#include <driver/gpio.h>
#include <nvs.h>
#include <nvs_flash.h>

// ── Version ──────────────────────────────────────────────────
#define FW_VERSION "0.5.1"

// ── Display ──────────────────────────────────────────────────
// Both displays show the same 16x2 text screens (the OLED draws them as a 16x2 grid).
#define LCD_COLS 16
#define LCD_ROWS 2

#if DISPLAY_KIND == DISPLAY_SH1106_SPI
#define DISPLAY_NAME "OLED"
#define OLED_SCK   39   // D0
#define OLED_MOSI  40   // D1
#define OLED_CS    41
#define OLED_DC    42
#define OLED_RES   2
// U8G2_R0 = the pin header along the top edge of the picture, which is how it sits in
// the printed case (header toward the back). U8G2_R2 turns the picture upside down.
#define OLED_ROTATION U8G2_R0
// The shop calls the module SSD1306 in its title and SH1106 in its spec table; 1.3"
// modules are almost always SH1106. If the picture sits 2 pixels off to one side with
// a stripe of noise along the other edge, it's an SSD1306: set this to 1.
#define OLED_IS_SSD1306 0
// Screen saver. OLEDs burn in: a picture left up for weeks leaves a ghost of itself.
// With no input for SCREEN_DIM_MS the screen dims; after SCREEN_OFF_MS it switches off
// and the brain goes back to the home screen. Any input wakes it (see wakeScreen()).
#define SCREEN_DIM_MS     60000UL    // 1 minute
#define SCREEN_OFF_MS     600000UL   // 10 minutes
#define OLED_CONTRAST     0xCF       // U8g2's default for this panel
#define OLED_CONTRAST_DIM 0x08
#else
#define DISPLAY_NAME "LCD"
#endif

// ── Pins ─────────────────────────────────────────────────────
#define ENC_CLK    4
#define ENC_DT     5
#define ENC_SW     6
#define ENC_STEPS_PER_DETENT 4   // quadrature steps per click: 4 for most EC11s (20 detents /
                                 // 20 pulses), 2 for 30 detents / 15 pulses. Firmware/BrainTest
                                 // shows which: one click reads +4 or +2 there.
#define ENC_REVERSE 0            // 1 if turning clockwise goes backwards through the menus
                                 // (or swap the CLK and DT wires)
#define BTN_LEFT   7
#define BTN_RIGHT  15
#define SDA_LEFT   10   // also the LCD's bus — see the wiring notes above
#define SCL_LEFT   11
#define SDA_RIGHT  12
#define SCL_RIGHT  13
#define I2C_FREQ   100000
#define INT_LEFT   16
#define INT_RIGHT  17
#define ADDR_LEFT  18
#define ADDR_RIGHT 21

// ── I2C module addresses ──────────────────────────────────────
#define ADDR_L1 0x10
#define ADDR_L2 0x11
#define ADDR_L3 0x12
#define ADDR_R1 0x20
#define ADDR_R2 0x21
#define ADDR_R3 0x22

// ── Timing ───────────────────────────────────────────────────
#define HEARTBEAT_MS     500
#define LONG_PRESS_MS    700
#define DEBOUNCE_MS      25
#define DISPLAY_PERIOD   120
#define EVENT_DISPLAY_MS 2000
#define HOTPLUG_SCAN_MS  3000   // how often a side with a free slot is re-enumerated
#define ACTIVE_SAVE_DELAY_MS 1500  // debounce for persisting encoder profile changes
#define LCD_RETRY_MS     5000   // re-probe for an LCD that wasn't found at boot

// ── WiFi ─────────────────────────────────────────────────────
#define AP_SSID "Cliqmod"
// SECURITY: there is no fixed AP password any more. The old one ("cliqmod1") was
// hard-coded here AND published in the README, so anyone in radio range could join the
// setup AP and — via /api/trigger — type arbitrary keystrokes into the host computer.
// A random per-device password is generated on first boot and stored in NVS; it's shown
// on the LCD's WiFi screen, printed on the serial log at boot and reported to the Mac
// companion app (see SERIAL_PROTOCOL.md, `device_info`).
#define AP_IP   IPAddress(192, 168, 4, 1)
#define SECURITY_NVS_NAMESPACE "security"
#define MDNS_HOSTNAME "cliqmod"          // reachable at cliqmod.local when in STA mode
#define WIFI_CONNECT_TIMEOUT_MS 15000    // how long to try joining a saved/submitted network
#define WIFI_NVS_NAMESPACE "wifi_cfg"    // separate NVS namespace from profile storage

// NOTE ON "semi-secure" credential storage:
// This is a single XOR-with-repeating-key obfuscation, NOT encryption. It stops a saved
// SSID/password from showing up as plain grep-able text if someone dumps the flash, but a
// motivated attacker with the firmware source (or this file) can trivially reverse it.
// Real protection requires ESP32 flash encryption, which needs eFuses burned via the
// ESP-IDF toolchain (not plain Arduino IDE) and is a ONE-WAY, irreversible operation on the
// chip — worth doing later if this ever leaves a trusted home network, not before.
static const uint8_t WIFI_OBFUSCATION_KEY[4] = {0x5A, 0xC3, 0x91, 0x2E};

// ── HID action types ─────────────────────────────────────────
#define ACTION_NONE      0
#define ACTION_KEY       1   // single key
#define ACTION_COMBO     2   // modifier + key  e.g. CTRL+Z
#define ACTION_STRING    3   // type a string
#define ACTION_COMPANION 4   // send to Mac companion app over serial (open app / run
                             // Shortcut / run AppleScript) instead of HID output

// When type == ACTION_COMPANION, the `modifier` byte (otherwise CTRL/SHIFT/ALT/GUI
// flags, meaningless here) is repurposed as the companion subtype:
#define COMPANION_OPEN_APP         0
#define COMPANION_RUN_SHORTCUT     1
#define COMPANION_RUN_APPLESCRIPT  2

// ── HID modifier flags (match USB HID spec) ──────────────────
#define MOD_CTRL  0x01
#define MOD_SHIFT 0x02
#define MOD_ALT   0x04
#define MOD_GUI   0x08

// ── Module types ─────────────────────────────────────────────
#define MODULE_UNKNOWN     0x00
#define MODULE_KNOB_SLIDER 0x01
#define MODULE_BUTTONS     0x02

// ── Module event types ───────────────────────────────────────
// These are the raw event types a module co-processor reports over I2C.
#define EVT_ENC_TURN      0x01
#define EVT_ENC_CLICK     0x02
#define EVT_ENC_HOLD_TURN 0x03
#define EVT_FADER         0x04
#define EVT_BUTTON        0x05

// These are BRAIN-SIDE-ONLY event types used when matching/firing mappings for encoder
// turns. The co-processor only reports EVT_ENC_TURN/EVT_ENC_HOLD_TURN with a signed delta —
// it doesn't distinguish direction as a separate event type. Previously the brain fired the
// *same* mapping regardless of turn direction, so "volume up" and "volume down" couldn't be
// mapped to the same knob's two directions. The brain now derives one of these from the
// delta's sign before matching against stored mappings; nothing about the module protocol
// or the Mapping struct's on-flash layout changes.
#define EVT_ENC_CW        0x11
#define EVT_ENC_CCW       0x12
#define EVT_ENC_HOLD_CW   0x13
#define EVT_ENC_HOLD_CCW  0x14

// ── Brain encoder / button sources ───────────────────────────
// NOTE: SRC_BRAIN_ENC_CLICK keeps its historical name and code (0xF0) so stored mappings
// stay valid, but it fires on a LONG PRESS of the encoder on the home screen — a short
// click is reserved for opening the menu. UI strings call it "Brain Enc Hold".
#define SRC_BRAIN_ENC_CLICK 0xF0
#define SRC_BRAIN_BTN_LEFT  0xF1
#define SRC_BRAIN_BTN_RIGHT 0xF2

// ── Limits ───────────────────────────────────────────────────
#define MAX_PROFILES 8
#define MAX_MAPPINGS 48  // per profile

// ============================================================
//  DATA STRUCTURES
// ============================================================

struct HIDAction {
  uint8_t type;        // ACTION_*
  uint8_t modifier;    // MOD_* flags combined
  uint8_t keycode;     // raw HID keycode
  char    str[64];     // for ACTION_STRING, or the companion payload for ACTION_COMPANION
};

// A mapping binds a source event to a HID action
struct Mapping {
  uint8_t   source;      // module address OR SRC_BRAIN_*
  uint8_t   controlId;   // which control on that module (0 for brain)
  uint8_t   eventType;   // EVT_* or 0 for brain click
  HIDAction action;
  char      label[20];   // shown on LCD and web UI
  bool      active;      // slot in use
};

struct Profile {
  char    name[20];
  Mapping mappings[MAX_MAPPINGS];
};

struct Module {
  bool    present;
  uint8_t address;
  uint8_t type;
  char    label[16];
  int     encValues[4];
  int     faderValues[4];
};


// ============================================================
//  GLOBALS
// ============================================================

// The ESP32-S3 has two I2C controllers: I2C0 (`Wire`) and I2C1 (`Wire1`). The LCD
// library (hd44780_I2Cexp) always talks through `Wire`, so the LCD shares the left bus.
// The OLED is on SPI and leaves both buses to the modules.
TwoWire       &WireLeft  = Wire;
TwoWire       &WireRight = Wire1;
#if DISPLAY_KIND == DISPLAY_LCD1602
hd44780_I2Cexp lcd;
#endif               // the OLED build's `lcd` is defined after the custom chars below
USBHIDKeyboard Keyboard;
// Faders report ABSOLUTE positions. A keyboard can only send key presses, so there is no
// way to express "volume = 63%" over keyboard HID — faders are sent as MIDI CC instead,
// which every DAW / Resolve / OBS-plugin understands (and they handle "pickup"/soft
// takeover host-side, since only the host knows the parameter's current value).
// (The host shows the port under the USB product name — see the USB note in setup().)
USBMIDI        MIDI("Cliqmod");
WebServer      server(80);
Preferences    prefs;

Profile profiles[MAX_PROFILES];
int     profileCount  = 0;
int     activeProfile = 0;
bool    profilesStorageOk = false;   // false if LittleFS couldn't be mounted

// Persisting an encoder-driven profile change is debounced (spinning through profiles
// shouldn't write flash on every detent).
bool          activeSavePending = false;
unsigned long activeSaveAt      = 0;

// LCD presence — the prototype often runs with no display attached, and every draw
// call would otherwise be a failed I2C transaction on the (shared) left module bus.
// (SPI is write-only, so the OLED can't be detected: in that build this is always true.)
bool          lcdOk          = false;
unsigned long lastLcdProbe   = 0;

// Security (see SECURITY_NVS_NAMESPACE)
String apPassword  = "";
String pairingCode = "";

Module leftModules[3];
Module rightModules[3];

// Encoder state machine
volatile bool intLeftFlag  = false;
volatile bool intRightFlag = false;

// Button debounce
bool          encBtnState  = false;
bool          encBtnLast   = false;
unsigned long encBtnTime   = 0;
bool          encLongFired = false;

bool          btnLState  = false;
bool          btnLLast   = false;
unsigned long btnLTime   = 0;

bool          btnRState  = false;
bool          btnRLast   = false;
unsigned long btnRTime   = 0;

// Display
unsigned long lastDisplayUpdate = 0;
bool          displayDirty      = true;
bool          lcdNeedsClear     = false;

// Screen saver (OLED build only, see SCREEN_DIM_MS)
enum ScreenPower { SCREEN_ON, SCREEN_DIM, SCREEN_OFF };
ScreenPower   screenPower       = SCREEN_ON;
unsigned long lastInputAt       = 0;

// Heartbeat
unsigned long lastHeartbeat = 0;
unsigned long lastSerialHeartbeat = 0;
unsigned long lastDeviceInfo = 0;
unsigned long lastHotplugScan = 0;
#define SERIAL_HEARTBEAT_MS 2000
#define DEVICE_INFO_MS      10000

// Menu
enum Screen {
  SCR_HOME,
  SCR_MENU,
  SCR_PROFILES,
  SCR_MAPPINGS,
  SCR_MAPPING_DETAIL,
  SCR_MODULES,
  SCR_WIFI,
  SCR_ABOUT
};
Screen  currentScreen  = SCR_HOME;
Screen  prevScreen     = SCR_HOME;
int     menuIndex      = 0;
// Which ACTIVE mapping is selected on SCR_MAPPINGS / SCR_MAPPING_DETAIL (0..count-1).
// Bug fix: navigation used to change this while the screens drew from menuIndex, so
// scrolling did nothing — and entering the detail screen reset menuIndex to 0, so it
// always showed the first mapping.
int     mappingIndex   = 0;

// Home screen page (0=profile/modules, 1=last event)
int homePage = 0;

// Event feedback
String        lastEventLabel = "";
unsigned long lastEventTime  = 0;

// Startup
bool          startupDone = false;
unsigned long startupTime = 0;
int           startupDots = 0;

// Menu items on SCR_MENU
const char* menuItems[] = { "Profiles", "Mappings", "Modules", "WiFi", "About" };
const int   MENU_COUNT  = 5;

// ── Network state ────────────────────────────────────────────
bool   wifiConnected  = false;   // true once STA join succeeds
bool   isAPMode        = true;   // true whenever the AP is broadcasting (setup or fallback)
String currentSTASSID  = "";     // SSID currently joined in STA mode, if any
String lastWifiError   = "";     // human-readable reason the last join attempt failed
bool   restartPending  = false;  // set after a successful join, restart happens in loop()
unsigned long restartAtMillis = 0;

// ── Diagnostics ──────────────────────────────────────────────
#define POWER_BUDGET_MAX_PER_SIDE 3   // module-count ceiling reported in the API; the real
                                      // limit is the shared USB current (README "Power budget")
uint32_t busRecoveriesLeft  = 0;
uint32_t busRecoveriesRight = 0;
unsigned long lastHeartbeatOkLeft  = 0;
unsigned long lastHeartbeatOkRight = 0;

// ============================================================
//  CUSTOM LCD CHARS
// ============================================================

byte charRight[8] = {0x00,0x08,0x0C,0x0E,0x0C,0x08,0x00,0x00};
byte charFull[8]  = {0x00,0x1F,0x1F,0x1F,0x1F,0x1F,0x00,0x00};
byte charEmpty[8] = {0x00,0x1F,0x11,0x11,0x11,0x1F,0x00,0x00};
byte charCheck[8] = {0x00,0x01,0x03,0x16,0x1C,0x08,0x00,0x00};

#define C_RIGHT 0
#define C_FULL  1
#define C_EMPTY 2
#define C_CHECK 3

// ============================================================
//  OLED (DISPLAY_SH1106_SPI only)
// ============================================================
//
// The 1.3" OLED, made to behave like the 16x2 LCD: the draw*() screens below write
// characters into a 16x2 grid with the same calls they use on the LCD (setCursor, print,
// write), and show() paints that grid onto the 128x64 panel. 16 columns of an 8-pixel
// font fill the 128-pixel width exactly. The custom LCD characters (C_RIGHT etc.) are
// drawn as shapes, sized to the font.
#if DISPLAY_KIND == DISPLAY_SH1106_SPI

#if OLED_IS_SSD1306
typedef U8G2_SSD1306_128X64_NONAME_F_4W_HW_SPI OledDriver;
#else
typedef U8G2_SH1106_128X64_NONAME_F_4W_HW_SPI OledDriver;
#endif

#define OLED_FONT   u8g2_font_8x13B_tr   // 8 px wide, ~9 px capitals
#define OLED_CELL_W 8
static const uint8_t OLED_BASELINE[LCD_ROWS] = { 21, 52 };   // one row per half
#define OLED_RULE_Y 31                                         // line between the rows

class OledText : public Print {
public:
  OledText() : panel(OLED_ROTATION, OLED_CS, OLED_DC, OLED_RES) { clear(); }

  // Same contract as hd44780's begin(): 0 = ready.
  int begin(int cols, int rows) {
    (void)cols; (void)rows;
    // U8g2 starts the SPI bus itself, either on the S3's default SPI pins (SCK 12,
    // MOSI 11, MISO 13, SS 10) or with the default MISO 13. GPIO 10-13 are the two module
    // I2C buses here, so a pin there would knock out a bus. Start SPI first on the OLED's
    // own pins, with no MISO: the core ignores any later SPI.begin().
    SPI.begin(OLED_SCK, -1, OLED_MOSI, -1);
    if (!panel.begin()) return 1;
    panel.setFont(OLED_FONT);
    panel.setFontMode(1);
    return 0;
  }

  void backlight() {}
  void createChar(uint8_t, const uint8_t *) {}   // the four symbols are drawn in show()
  void setDim(bool dim) { panel.setContrast(dim ? OLED_CONTRAST_DIM : OLED_CONTRAST); }
  void setOff(bool off) { isOff = off; panel.setPowerSave(off ? 1 : 0); }
  void clear() { memset(grid, ' ', sizeof(grid)); col = row = 0; }
  void setCursor(int c, int r) { col = c; row = r; }

  size_t write(uint8_t ch) override {
    if (row >= 0 && row < LCD_ROWS && col >= 0 && col < LCD_COLS) grid[row][col] = ch;
    col++;                  // like the LCD: anything past column 16 just isn't shown
    return 1;
  }
  // No `using Print::write`: that would make lcd.write(C_RIGHT), i.e. write(0), ambiguous
  // with write(const char *). hd44780 hides those overloads the same way.

  void show() {
    if (isOff) return;      // the grid keeps updating; it's painted again on wake
    panel.clearBuffer();
    for (int r = 0; r < LCD_ROWS; r++) {
      int y = OLED_BASELINE[r];
      for (int c = 0; c < LCD_COLS; c++) {
        uint8_t ch = grid[r][c];
        int x = c * OLED_CELL_W;
        if (ch <= C_CHECK)                 drawSymbol(ch, x, y);
        else if (ch > ' ' && ch < 0x7F)   panel.drawGlyph(x, y, ch);
      }
    }
    panel.drawHLine(0, OLED_RULE_Y, 128);
    panel.sendBuffer();
  }

private:
  OledDriver panel;
  char grid[LCD_ROWS][LCD_COLS];
  int  col = 0, row = 0;
  bool isOff = false;

  // x = left edge of the 8 px cell, y = text baseline. Capitals span y-9 .. y-1.
  void drawSymbol(uint8_t sym, int x, int y) {
    switch (sym) {
      case C_RIGHT:                            // ▶ 5 wide, 9 tall
        for (int i = 0; i < 5; i++) panel.drawVLine(x + 1 + i, y - 9 + i, 9 - 2 * i);
        break;
      case C_FULL:  panel.drawBox(x + 1, y - 8, 6, 7);   break;
      case C_EMPTY: panel.drawFrame(x + 1, y - 8, 6, 7); break;
      case C_CHECK:                            // ✓ two pixels thick
        for (int t = 0; t < 2; t++) {
          panel.drawLine(x,     y - 4 - t, x + 3, y - 1 - t);
          panel.drawLine(x + 3, y - 1 - t, x + 7, y - 9 - t);
        }
        break;
    }
  }
};

OledText lcd;   // named like the LCD so the draw*() screens work on both

#endif  // DISPLAY_SH1106_SPI

// ============================================================
//  FLASH STORAGE
// ============================================================

// strncpy doesn't guarantee null-termination if src is >= destSize chars long — the
// original /api/mappings handler had exactly this bug: a label of 19+ chars from a
// client request could leave mp.label unterminated, and every later read of it
// (LCD printing, JSON serialization) would run past the buffer into whatever struct
// field happens to sit next in memory. This always truncates safely.
void safeCopy(char *dest, const char *src, size_t destSize) {
  strncpy(dest, src, destSize - 1);
  dest[destSize - 1] = '\0';
}
// (Kept below all globals/types on purpose: the Arduino builder inserts its generated
// function prototypes just before the first function definition in the sketch.)

void initDefaultProfiles() {
  // Bug fix: start from a clean slate. This runs after a failed/partial load too, and
  // previously left stale bytes (and an activeProfile index of up to 7) behind while
  // profileCount dropped back to 5 — an out-of-range activeProfile then indexed
  // garbage in every LCD / JSON / HID path.
  memset(profiles, 0, sizeof(profiles));
  activeProfile = 0;

  profileCount = 5;
  const char* names[] = { "Default", "DAW", "Video Edit", "Gaming", "Custom" };
  for (int i = 0; i < profileCount; i++) {
    safeCopy(profiles[i].name, names[i], sizeof(profiles[i].name));
  }

  // Long-press of the brain encoder on the home screen = Ctrl+Z (undo)
  profiles[0].mappings[0].active     = true;
  profiles[0].mappings[0].source     = SRC_BRAIN_ENC_CLICK;
  profiles[0].mappings[0].controlId  = 0;
  profiles[0].mappings[0].eventType  = 0;
  profiles[0].mappings[0].action     = { ACTION_COMBO, MOD_CTRL, 'z', "" };
  safeCopy(profiles[0].mappings[0].label, "Undo", sizeof(profiles[0].mappings[0].label));

  // Left button = Ctrl+Y (redo)
  profiles[0].mappings[1].active     = true;
  profiles[0].mappings[1].source     = SRC_BRAIN_BTN_LEFT;
  profiles[0].mappings[1].controlId  = 0;
  profiles[0].mappings[1].eventType  = 0;
  profiles[0].mappings[1].action     = { ACTION_COMBO, MOD_CTRL, 'y', "" };
  safeCopy(profiles[0].mappings[1].label, "Redo", sizeof(profiles[0].mappings[1].label));

  // Right button = Ctrl+S (save)
  profiles[0].mappings[2].active     = true;
  profiles[0].mappings[2].source     = SRC_BRAIN_BTN_RIGHT;
  profiles[0].mappings[2].controlId  = 0;
  profiles[0].mappings[2].eventType  = 0;
  profiles[0].mappings[2].action     = { ACTION_COMBO, MOD_CTRL, 's', "" };
  safeCopy(profiles[0].mappings[2].label, "Save", sizeof(profiles[0].mappings[2].label));
}

// Bump this whenever the Profile / Mapping / HIDAction layout changes. Profiles are
// stored as raw struct bytes, so a layout change makes previously-saved data
// unreadable; the header below lets us detect that and reset cleanly instead of
// loading garbage.
//
// v1 -> v2: HIDAction.str grew from 20 to 64 chars (companion action payloads).
// v2 -> v3: moved from NVS to LittleFS (see below). Layout unchanged, but v2 data never
//           made it to flash in the first place, so there is nothing to migrate.
#define PROFILE_SCHEMA_VERSION 3

// WHY NOT NVS: sizeof(Profile) is 4,388 bytes (20 + 48 × 91). The five default profiles
// alone are ~21.9 KB, and MAX_PROFILES × MAX_MAPPINGS would be ~35 KB — but the NVS
// partition in every stock ESP32-S3 partition table is 20 KB (0x5000), one 4 KB page of
// which is always reserved for garbage collection, and the WiFi driver + PHY calibration
// already live there. putBytes() failed silently, so every profile/mapping change was
// lost on reboot. (Confirmed on a real board: an NVS dump showed no profile data at
// all.) LittleFS uses the much larger "spiffs" partition and has no such limit.
#define PROFILES_PATH     "/profiles.bin"
#define PROFILES_TMP_PATH "/profiles.tmp"
#define PROFILES_MAGIC    0x50514C43UL   // "CLQP"

struct ProfilesFileHeader {
  uint32_t magic;
  uint16_t schema;
  uint16_t profileSize;
  uint8_t  count;
  uint8_t  reserved[3];
};

// The active profile index is tiny and changes often (encoder spins), so it stays in NVS.
void saveActiveProfileIndex() {
  prefs.begin("cliqmod", false);
  prefs.putUChar("active", (uint8_t)activeProfile);
  prefs.end();
}

// Writes to a temp file first and renames it over the real one, so a power cut mid-save
// leaves the previous good copy intact instead of a truncated file.
bool saveProfiles() {
  saveActiveProfileIndex();
  activeSavePending = false;
  if (!profilesStorageOk) {
    Serial.println("[FS] Not mounted - profiles NOT saved");
    return false;
  }

  File f = LittleFS.open(PROFILES_TMP_PATH, FILE_WRITE);
  if (!f) { Serial.println("[FS] Could not open temp file"); return false; }

  ProfilesFileHeader h = {};
  h.magic       = PROFILES_MAGIC;
  h.schema      = PROFILE_SCHEMA_VERSION;
  h.profileSize = (uint16_t)sizeof(Profile);
  h.count       = (uint8_t)profileCount;

  size_t expected = sizeof(h) + sizeof(Profile) * profileCount;
  size_t written  = f.write((const uint8_t *)&h, sizeof(h));
  written += f.write((const uint8_t *)profiles, sizeof(Profile) * profileCount);
  f.close();

  if (written != expected) {
    Serial.printf("[FS] Short write (%u of %u bytes) - profiles NOT saved\n",
                  (unsigned)written, (unsigned)expected);
    LittleFS.remove(PROFILES_TMP_PATH);
    return false;
  }
  if (!LittleFS.rename(PROFILES_TMP_PATH, PROFILES_PATH)) {
    // Some VFS layers refuse to rename over an existing file — fall back to replace.
    LittleFS.remove(PROFILES_PATH);
    if (!LittleFS.rename(PROFILES_TMP_PATH, PROFILES_PATH)) {
      Serial.println("[FS] Rename failed - profiles NOT saved");
      return false;
    }
  }
  Serial.printf("[FS] Saved %d profiles (%u bytes)\n", profileCount, (unsigned)expected);
  return true;
}

void loadProfiles() {
  // Old firmware (schema <= 2) kept profile keys in the "cliqmod" NVS namespace. Those
  // writes mostly failed, but any partial leftovers still eat scarce NVS space — clear
  // them once so the WiFi driver isn't starved.
  prefs.begin("cliqmod", false);
  if (prefs.isKey("schema") || prefs.isKey("pCount")) {
    prefs.clear();
    Serial.println("[NVS] Cleared legacy profile keys");
  }
  int storedActive = prefs.getUChar("active", 0);
  prefs.end();

  profilesStorageOk = LittleFS.begin(true);   // formats the partition on first use
  if (!profilesStorageOk) {
    Serial.println("[FS] LittleFS mount failed - is there a 'spiffs' partition? "
                   "Profiles will work but won't survive a reboot.");
    initDefaultProfiles();
    return;
  }

  File f = LittleFS.open(PROFILES_PATH, FILE_READ);
  if (!f) {
    Serial.println("[FS] No saved profiles yet - using defaults");
    initDefaultProfiles();
    saveProfiles();
    return;
  }

  ProfilesFileHeader h = {};
  bool ok = f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) &&
            h.magic == PROFILES_MAGIC &&
            h.schema == PROFILE_SCHEMA_VERSION &&
            h.profileSize == sizeof(Profile) &&
            h.count >= 1 && h.count <= MAX_PROFILES;
  if (ok) {
    memset(profiles, 0, sizeof(profiles));
    size_t want = sizeof(Profile) * h.count;
    ok = f.read((uint8_t *)profiles, want) == want;
  }
  f.close();

  if (!ok) {
    Serial.println("[FS] Saved profiles unreadable / wrong schema - resetting to defaults");
    initDefaultProfiles();
    saveProfiles();
    return;
  }

  profileCount = h.count;
  for (int i = 0; i < profileCount; i++) {
    // Defensive: every LCD / JSON read assumes valid C strings, even if flash is corrupt.
    profiles[i].name[sizeof(profiles[i].name) - 1] = '\0';
    for (int j = 0; j < MAX_MAPPINGS; j++) {
      Mapping &m = profiles[i].mappings[j];
      m.label[sizeof(m.label) - 1]           = '\0';
      m.action.str[sizeof(m.action.str) - 1] = '\0';
    }
  }
  activeProfile = constrain(storedActive, 0, profileCount - 1);
  Serial.printf("[FS] Loaded %d profiles (schema %d), active %d\n",
                profileCount, PROFILE_SCHEMA_VERSION, activeProfile);
}

// Called from the encoder / API whenever the active profile changes.
void setActiveProfile(int idx, bool persistNow) {
  if (idx < 0 || idx >= profileCount) return;
  activeProfile = idx;
  displayDirty  = true;
  if (persistNow) {
    saveActiveProfileIndex();
    activeSavePending = false;
  } else {
    activeSavePending = true;
    activeSaveAt      = millis() + ACTIVE_SAVE_DELAY_MS;
  }
}

// ============================================================
//  SECURITY — per-device AP password + API pairing code
// ============================================================

// Unambiguous alphabet (no 0/O/1/I/L) so codes can be read off a 16x2 LCD and typed.
static const char CODE_ALPHABET[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";

String randomCode(int len) {
  String s;
  for (int i = 0; i < len; i++) {
    s += CODE_ALPHABET[esp_random() % (sizeof(CODE_ALPHABET) - 1)];
  }
  return s;
}

void loadOrCreateSecrets() {
  prefs.begin(SECURITY_NVS_NAMESPACE, false);
  apPassword  = prefs.getString("apPass", "");
  pairingCode = prefs.getString("pairCode", "");
  bool needAp = apPassword.length() < 8, needPair = pairingCode.length() < 6;
  if (needAp || needPair) {
    // esp_random() is only a true RNG while the radio (or this entropy source) is on.
    // This runs before WiFi starts, so switch the SAR-ADC noise source on explicitly —
    // otherwise first-boot secrets would come from a pseudo-random sequence.
    bootloader_random_enable();
    if (needAp)   { apPassword  = randomCode(10); prefs.putString("apPass",   apPassword);  }
    if (needPair) { pairingCode = randomCode(6);  prefs.putString("pairCode", pairingCode); }
    bootloader_random_disable();
  }
  prefs.end();
}

// ============================================================
//  WIFI CREDENTIAL STORAGE (semi-secure — see WIFI_OBFUSCATION_KEY note above)
// ============================================================

// XOR is its own inverse, so the same function obfuscates and de-obfuscates.
// Operates on raw bytes (not a null-terminated string) so it's safe even if a
// byte happens to XOR to 0x00 partway through — that's why this uses putBytes/
// getBytes rather than putString/getString, which would silently truncate at
// the first null byte.
void xorBuffer(uint8_t *buf, size_t len) {
  for (size_t i = 0; i < len; i++) {
    buf[i] ^= WIFI_OBFUSCATION_KEY[i % sizeof(WIFI_OBFUSCATION_KEY)];
  }
}

void saveWifiCreds(const String &ssid, const String &pass) {
  uint8_t ssidBuf[33] = {0};  // max SSID 32 chars + null
  uint8_t passBuf[65] = {0};  // max WPA2 password 64 chars + null
  ssid.getBytes(ssidBuf, sizeof(ssidBuf));
  pass.getBytes(passBuf, sizeof(passBuf));

  xorBuffer(ssidBuf, sizeof(ssidBuf));
  xorBuffer(passBuf, sizeof(passBuf));

  prefs.begin(WIFI_NVS_NAMESPACE, false);
  prefs.putBytes("ssid", ssidBuf, sizeof(ssidBuf));
  prefs.putBytes("pass", passBuf, sizeof(passBuf));
  prefs.putBool("hasCreds", true);
  prefs.end();
  Serial.println("[WIFI] Credentials saved (obfuscated)");
}

// Returns true if saved credentials were found; fills ssid/pass.
bool loadWifiCreds(String &ssid, String &pass) {
  prefs.begin(WIFI_NVS_NAMESPACE, true);
  bool has = prefs.getBool("hasCreds", false);
  if (!has) { prefs.end(); return false; }

  uint8_t ssidBuf[33] = {0};
  uint8_t passBuf[65] = {0};
  prefs.getBytes("ssid", ssidBuf, sizeof(ssidBuf));
  prefs.getBytes("pass", passBuf, sizeof(passBuf));
  prefs.end();

  xorBuffer(ssidBuf, sizeof(ssidBuf));
  xorBuffer(passBuf, sizeof(passBuf));
  ssidBuf[32] = '\0';  // guard against a corrupted/unterminated buffer
  passBuf[64] = '\0';

  ssid = String((char*)ssidBuf);
  pass = String((char*)passBuf);
  return true;
}

void forgetWifiCreds() {
  prefs.begin(WIFI_NVS_NAMESPACE, false);
  prefs.clear();
  prefs.end();
  Serial.println("[WIFI] Credentials forgotten");
}

void startAPMode() {
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, apPassword.c_str());
  isAPMode      = true;
  wifiConnected = false;
  currentSTASSID = "";
  Serial.printf("[WIFI] AP mode - SSID '%s', IP %s\n",
                AP_SSID, WiFi.softAPIP().toString().c_str());
}

// Attempts to join the given network. Assumes WiFi.mode() has already been set by the
// caller (WIFI_STA for a clean boot-time attempt, WIFI_AP_STA if the AP needs to stay
// alive so an in-progress HTTP request from the setup page doesn't get dropped mid-join).
bool tryConnectSTA(const String &ssid, const String &pass, unsigned long timeoutMs) {
  Serial.printf("[WIFI] Joining '%s'...\n", ssid.c_str());
  WiFi.begin(ssid.c_str(), pass.c_str());

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
    delay(250);
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected  = true;
    currentSTASSID = ssid;
    lastWifiError  = "";
    Serial.printf("[WIFI] Connected - IP %s\n", WiFi.localIP().toString().c_str());

    if (MDNS.begin(MDNS_HOSTNAME)) {
      MDNS.addService("http", "tcp", 80);
      Serial.printf("[WIFI] mDNS up - http://%s.local\n", MDNS_HOSTNAME);
    } else {
      Serial.println("[WIFI] mDNS failed to start (non-fatal)");
    }
    return true;
  }

  wifiConnected = false;
  lastWifiError = "Could not reach that network — check the password and try again";
  Serial.println("[WIFI] Join failed/timed out");
  // Only clear the STA connection attempt — NOT the radio. If this is called while
  // WIFI_AP_STA is active (a join attempt from the setup page), passing true here would
  // stop WiFi entirely and kill the AP mid-request, dropping the client before the
  // failure response could even reach their browser.
  WiFi.disconnect(false);
  return false;
}

// The Arduino WiFi library defaults to persistent=true, which makes the ESP-IDF WiFi
// driver keep its OWN copy of the STA SSID + password (and the AP config) in the
// "nvs.net80211" namespace — in plain text. That silently defeated the obfuscated
// storage above: a flash dump showed the home network credentials in the clear either
// way. Credentials now live only in our namespace and the driver keeps its config in RAM.
//
// Deleting NVS keys only marks them erased; the bytes stay on flash until the page is
// recycled. So the leftovers from older firmware are scrubbed ONCE by backing up our own
// keys, erasing the whole NVS partition and restoring them. (The PHY calibration that
// also lives there is simply redone on the next WiFi start.)
bool driverStoreHasSecrets() {
  nvs_iterator_t it = nullptr;
  esp_err_t err = nvs_entry_find(NVS_DEFAULT_PART_NAME, "nvs.net80211", NVS_TYPE_ANY, &it);
  bool found = false;
  while (err == ESP_OK) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    if (strcmp(info.key, "ap.sndchan") != 0) { found = true; break; }   // channel byte only
    err = nvs_entry_next(&it);
  }
  nvs_release_iterator(it);
  return found;
}

void scrubNvsOnce() {
  prefs.begin(SECURITY_NVS_NAMESPACE, true);
  bool done = prefs.getBool("nvsScrub", false);
  prefs.end();
  if (done && !driverStoreHasSecrets()) return;

  uint8_t ssidBuf[33] = {0}, passBuf[65] = {0};
  prefs.begin(WIFI_NVS_NAMESPACE, true);
  bool hasCreds = prefs.getBool("hasCreds", false);
  if (hasCreds) {
    prefs.getBytes("ssid", ssidBuf, sizeof(ssidBuf));   // still obfuscated — copied as-is
    prefs.getBytes("pass", passBuf, sizeof(passBuf));
  }
  prefs.end();

  nvs_flash_deinit();
  nvs_flash_erase();
  nvs_flash_init();

  if (hasCreds) {
    prefs.begin(WIFI_NVS_NAMESPACE, false);
    prefs.putBytes("ssid", ssidBuf, sizeof(ssidBuf));
    prefs.putBytes("pass", passBuf, sizeof(passBuf));
    prefs.putBool("hasCreds", true);
    prefs.end();
  }
  prefs.begin(SECURITY_NVS_NAMESPACE, false);
  prefs.putString("apPass",   apPassword);
  prefs.putString("pairCode", pairingCode);
  prefs.putBool("nvsScrub", true);
  prefs.end();
  saveActiveProfileIndex();
  memset(passBuf, 0, sizeof(passBuf));
  Serial.println("[NVS] One-time scrub of plaintext WiFi data left by older firmware - done");
}

// Called once at boot. Tries saved credentials first; falls back to AP setup mode.
void setupNetworking() {
  scrubNvsOnce();            // needs apPassword/pairingCode loaded — runs after secrets
  WiFi.persistent(false);   // must precede the first WiFi.mode() call
  String ssid, pass;
  if (loadWifiCreds(ssid, pass) && ssid.length() > 0) {
    WiFi.mode(WIFI_STA);
    if (tryConnectSTA(ssid, pass, WIFI_CONNECT_TIMEOUT_MS)) {
      isAPMode = false;
      return;
    }
    // Saved credentials didn't work this time (router off, moved networks, etc.) —
    // fall back to AP so the device is still reachable, without erasing what's saved.
    startAPMode();
    return;
  }
  // No credentials saved yet — first-run setup AP.
  startAPMode();
}

// ============================================================
//  HID OUTPUT
// ============================================================

// Named keys, used in BOTH directions. The first entry for a given code is the canonical
// name that actionToComboString() emits. Bug fix: the reverse direction used to know
// only printable ASCII and F1-F12, so a stored ENTER / ESC / TAB / arrow / DELETE mapping
// came back from /api/state with keycombo "" — and since clients save a profile by
// re-sending its whole mapping list, the next save from the app or web UI silently
// turned every such mapping into a no-op.
struct KeyName { const char *name; uint8_t code; };
static const KeyName KEY_NAMES[] = {
  {"SPACE", ' '},              {"PLUS", '+'},
  {"ENTER", KEY_RETURN},       {"RETURN", KEY_RETURN},
  {"ESC", KEY_ESC},            {"ESCAPE", KEY_ESC},
  {"TAB", KEY_TAB},
  {"DELETE", KEY_DELETE},      {"DEL", KEY_DELETE},
  {"BKSP", KEY_BACKSPACE},     {"BACKSPACE", KEY_BACKSPACE},
  {"UP", KEY_UP_ARROW},        {"DOWN", KEY_DOWN_ARROW},
  {"LEFT", KEY_LEFT_ARROW},    {"RIGHT", KEY_RIGHT_ARROW},
  {"HOME", KEY_HOME},          {"END", KEY_END},
  {"PGUP", KEY_PAGE_UP},       {"PAGEUP", KEY_PAGE_UP},
  {"PGDN", KEY_PAGE_DOWN},     {"PAGEDOWN", KEY_PAGE_DOWN},
  {"INSERT", KEY_INSERT},      {"CAPSLOCK", KEY_CAPS_LOCK},
  {"PRTSC", KEY_PRINT_SCREEN}, {"PRINTSCREEN", KEY_PRINT_SCREEN},
};

// Returns 0 if the name isn't a known special key. Handles F1-F24 too.
uint8_t keyCodeFromName(const char *name) {
  for (const KeyName &k : KEY_NAMES) {
    if (strcmp(name, k.name) == 0) return k.code;
  }
  if (name[0] == 'F' && strlen(name) >= 2 && strlen(name) <= 3 &&
      isdigit((unsigned char)name[1]) && (name[2] == '\0' || isdigit((unsigned char)name[2]))) {
    int fn = atoi(name + 1);
    if (fn >= 1  && fn <= 12) return KEY_F1  + (fn - 1);
    if (fn >= 13 && fn <= 24) return KEY_F13 + (fn - 13);
  }
  return 0;
}

// Inverse of keyCodeFromName — "" if there's no name for it.
String keyNameFromCode(uint8_t code) {
  for (const KeyName &k : KEY_NAMES) {
    if (k.code == code) return String(k.name);
  }
  if (code >= KEY_F1  && code <= KEY_F12) return "F" + String(code - KEY_F1 + 1);
  if (code >= KEY_F13 && code <= KEY_F24) return "F" + String(code - KEY_F13 + 13);
  return "";
}

// Parse a keycombo string like "CTRL+Z" or "SHIFT+ALT+F4" into HIDAction
HIDAction parseKeyCombo(const char* combo) {
  HIDAction a = {ACTION_NONE, 0, 0, ""};
  if (strlen(combo) == 0) return a;

  char buf[64];
  strncpy(buf, combo, 63);
  buf[63] = '\0';

  // Convert to uppercase for parsing
  for (int i = 0; buf[i]; i++) buf[i] = toupper(buf[i]);

  uint8_t mod = 0;
  char *token = strtok(buf, "+");
  char *lastToken = nullptr;

  while (token != nullptr) {
    if      (strcmp(token, "CTRL")    == 0) mod |= MOD_CTRL;
    else if (strcmp(token, "CONTROL") == 0) mod |= MOD_CTRL;
    else if (strcmp(token, "SHIFT")   == 0) mod |= MOD_SHIFT;
    else if (strcmp(token, "ALT")     == 0) mod |= MOD_ALT;
    else if (strcmp(token, "OPT")     == 0) mod |= MOD_ALT;   // macOS name for ALT
    else if (strcmp(token, "OPTION")  == 0) mod |= MOD_ALT;
    else if (strcmp(token, "GUI")     == 0) mod |= MOD_GUI;
    else if (strcmp(token, "WIN")     == 0) mod |= MOD_GUI;
    else if (strcmp(token, "WINDOWS") == 0) mod |= MOD_GUI;
    // Bug fix: CMD/COMMAND/META were missing entirely, so "CMD+C" treated CMD as the
    // key, then C overwrote it — the modifier was silently dropped and you got a bare
    // "c". Every Mac shortcut was broken by this.
    else if (strcmp(token, "CMD")     == 0) mod |= MOD_GUI;
    else if (strcmp(token, "COMMAND") == 0) mod |= MOD_GUI;
    else if (strcmp(token, "META")    == 0) mod |= MOD_GUI;
    // Only the FIRST non-modifier token counts as the key. Previously a later token
    // silently overwrote an earlier one, so a typo'd modifier ("CTLR+C") quietly
    // became a plain "c" press instead of failing visibly.
    else if (lastToken == nullptr) lastToken = token;
    token = strtok(nullptr, "+");
  }

  a.modifier = mod;

  // Modifier-only action, e.g. "GUI" on its own to open the Windows Start menu.
  // Bug fix: this previously returned ACTION_NONE and did nothing at all, which is
  // why the Windows "Open App" macro silently failed.
  if (lastToken == nullptr) {
    if (mod == 0) return a;              // nothing usable in the string at all
    a.type    = ACTION_COMBO;
    a.keycode = 0;                       // executeAction() treats 0 as "modifiers only"
    return a;
  }

  // Single character key. NOTE: only ASCII works here — see the comment on
  // ACTION_STRING in executeAction() for why non-ASCII (ü, ç, ş...) can't be sent
  // over plain HID.
  if (strlen(lastToken) == 1) {
    a.type    = (mod > 0) ? ACTION_COMBO : ACTION_KEY;
    a.keycode = tolower(lastToken[0]);
    return a;
  }

  // Special keys
  uint8_t named = keyCodeFromName(lastToken);
  if (named != 0) {
    a.type    = ACTION_KEY;
    a.keycode = named;
  }

  if (mod > 0 && a.type == ACTION_KEY) a.type = ACTION_COMBO;
  return a;
}

// ============================================================
//  MAC COMPANION SERIAL PROTOCOL — see SERIAL_PROTOCOL.md
// ============================================================

uint32_t companionRequestCounter = 0;

String companionSubtypeToString(uint8_t s) {
  switch (s) {
    case COMPANION_OPEN_APP:        return "openApp";
    case COMPANION_RUN_SHORTCUT:    return "runShortcut";
    case COMPANION_RUN_APPLESCRIPT: return "runAppleScript";
    default:                        return "unknown";
  }
}

uint8_t companionSubtypeFromString(const String &s) {
  if (s == "runShortcut")     return COMPANION_RUN_SHORTCUT;
  if (s == "runAppleScript")  return COMPANION_RUN_APPLESCRIPT;
  return COMPANION_OPEN_APP;
}

// Every protocol line shares this framing so the Mac app can tell a structured message
// apart from the plain [WIFI]/[MACRO]/etc. debug logs sharing the same serial stream.
void sendSerialProtocolLine(const String &json) {
  Serial.print("CLIQ1|");
  Serial.println(json);
}

void emitCompanionAction(HIDAction &action) {
  companionRequestCounter++;
  JsonDocument doc;
  doc["type"]      = "companion_action";
  doc["requestId"] = companionRequestCounter;
  doc["subtype"]   = companionSubtypeToString(action.modifier);
  doc["payload"]   = action.str;
  String out; serializeJson(doc, out);
  sendSerialProtocolLine(out);
}

void emitSerialHeartbeat() {
  JsonDocument doc;
  doc["type"]          = "heartbeat";
  doc["firmware"]      = FW_VERSION;
  doc["activeProfile"] = activeProfile;
  doc["profileName"]   = profiles[activeProfile].name;
  String out; serializeJson(doc, out);
  sendSerialProtocolLine(out);
}

String currentIP() {
  return isAPMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
}

// Everything a user needs to pair, delivered over USB only (physical access). This is
// what lets the Mac companion app show the setup-AP password and the API pairing code
// when no LCD is attached.
void emitDeviceInfo() {
  JsonDocument doc;
  doc["type"]        = "device_info";
  doc["firmware"]    = FW_VERSION;
  doc["mode"]        = isAPMode ? "ap" : "sta";
  doc["ip"]          = currentIP();
  doc["hostname"]    = String(MDNS_HOSTNAME) + ".local";
  doc["apSsid"]      = AP_SSID;
  doc["apPassword"]  = apPassword;
  doc["pairingCode"] = pairingCode;
  String out; serializeJson(doc, out);
  sendSerialProtocolLine(out);
}

void executeAction(HIDAction &action) {
  switch (action.type) {
    case ACTION_NONE: break;
    case ACTION_KEY:
      Keyboard.press(action.keycode);
      delay(15);
      Keyboard.release(action.keycode);
      break;
    case ACTION_COMBO: {
      // Map modifier flags to actual modifier keycodes
      if (action.modifier & MOD_CTRL)  Keyboard.press(KEY_LEFT_CTRL);
      if (action.modifier & MOD_SHIFT) Keyboard.press(KEY_LEFT_SHIFT);
      if (action.modifier & MOD_ALT)   Keyboard.press(KEY_LEFT_ALT);
      if (action.modifier & MOD_GUI)   Keyboard.press(KEY_LEFT_GUI);
      delay(5);
      // keycode 0 means "modifiers only" (e.g. tapping GUI alone to open the Start
      // menu / Spotlight) — pressing keycode 0 would send a meaningless null keypress.
      if (action.keycode != 0) {
        Keyboard.press(action.keycode);
        delay(15);
      } else {
        delay(15);
      }
      Keyboard.releaseAll();
      break;
    }
    case ACTION_STRING:
      // LIMITATION — non-ASCII does not work here, and this is inherent to USB HID
      // rather than a bug we can patch: HID transmits *keycodes* (physical key
      // positions), not characters. The host OS decides which character each keycode
      // produces, using whatever keyboard layout is currently selected. So:
      //   - Characters with no key on a US layout (ü, ç, ş, ğ, ı, ö) cannot be sent.
      //   - Even ASCII punctuation can come out wrong if the host is set to a non-US
      //     layout (a Turkish Q layout will produce different characters for several
      //     keys than this US-layout keymap assumes).
      // The way around this would be a companion-app "type text" action that injects
      // Unicode on the host side — that subtype does NOT exist yet (only openApp /
      // runShortcut / runAppleScript do), so for now keep strings to US-layout ASCII.
      Keyboard.print(action.str);
      break;
    case ACTION_COMPANION:
      // Not a HID action at all — handed off to the Mac companion app over serial.
      // Works from both physical module events (via fireMappingForSource) and
      // /api/trigger, since both funnel through this same function.
      emitCompanionAction(action);
      break;
  }
}

void fireMappingForSource(uint8_t source, uint8_t controlId, uint8_t eventType) {
  Profile &p = profiles[activeProfile];
  for (int i = 0; i < MAX_MAPPINGS; i++) {
    Mapping &m = p.mappings[i];
    if (!m.active) continue;
    if (m.source == source &&
        m.controlId == controlId &&
        m.eventType == eventType) {
      executeAction(m.action);
      lastEventLabel = String(m.label);
      lastEventTime  = millis();
      displayDirty   = true;
      Serial.printf("[MACRO] Fired: %s\n", m.label);
      return;
    }
  }
  Serial.printf("[MACRO] No mapping for src=0x%02X ctrl=%d evt=0x%02X\n",
                source, controlId, eventType);
}

// ============================================================
//  I2C / MODULES
// ============================================================

// ── Module bus protocol (brain side) ─────────────────────────
// Position-based addressing CANNOT work with a single ADDR wire bussed to every module:
// they would all see identical pulses and pick identical addresses. ADDR is therefore a
// daisy-chained ENABLE signal (ADDR_IN on a module's brain-facing connector, ADDR_OUT on
// its far connector — see README "Module bus protocol"):
//   1. Brain drives ADDR low ≥ 5 ms  -> every module forgets its address and drives its
//      own ADDR_OUT low (so the reset ripples down the chain).
//   2. Brain drives ADDR high        -> only the FIRST module is enabled; an enabled,
//      unaddressed module answers at MODULE_DEFAULT_ADDR.
//   3. Brain writes [CMD_SET_ADDR, addr] to MODULE_DEFAULT_ADDR -> the module adopts
//      `addr` and raises its ADDR_OUT, enabling the next module, which now answers at
//      MODULE_DEFAULT_ADDR. Repeat until nothing answers.
// Hot-plug falls out for free: a module snapped onto the end of a chain powers up
// unaddressed, is enabled by its neighbour's ADDR_OUT, and shows up at the default
// address on the next periodic scan.
#define MODULE_DEFAULT_ADDR 0x08
#define REG_EVENT           0x00   // read 4 bytes: type, controlId, delta, value
#define REG_TYPE            0x01   // read 1 byte: MODULE_*
#define REG_LABEL           0x02   // read up to 15 bytes of ASCII
#define CMD_SET_ADDR        0xA0   // write [CMD_SET_ADDR, newAddress]

uint8_t chainBaseAddress(int addrPin) { return (addrPin == ADDR_LEFT) ? 0x10 : 0x20; }

void clearModule(Module &m) {
  m = Module{};   // present=false, address=0, type=MODULE_UNKNOWN, empty label, zeroed values
}

// SDA held low by a slave that lost sync mid-byte is THE classic I2C lockup.
bool sdaStuckLow(int sda) {
  return gpio_get_level((gpio_num_t)sda) == 0;
}

// Standard recovery: clock SCL until the stuck slave releases SDA, then send a STOP.
// Bug fix: the old version left the I2C peripheral attached and drove SDA/SCL
// PUSH-PULL. Driving a line HIGH while a slave is actively pulling it LOW is a direct
// short between two outputs — exactly the situation this function exists for. I2C lines
// must only ever be driven low or released (open-drain).
void recoverI2CBus(TwoWire &bus, int sda, int scl) {
  bus.end();
  pinMode(sda, INPUT_PULLUP);
  pinMode(scl, OUTPUT_OPEN_DRAIN);
  digitalWrite(scl, HIGH);
  delayMicroseconds(5);
  for (int i = 0; i < 9 && digitalRead(sda) == LOW; i++) {
    digitalWrite(scl, LOW);  delayMicroseconds(5);
    digitalWrite(scl, HIGH); delayMicroseconds(5);
  }
  // STOP condition: SDA rises while SCL is high.
  pinMode(sda, OUTPUT_OPEN_DRAIN);
  digitalWrite(scl, LOW);  delayMicroseconds(5);
  digitalWrite(sda, LOW);  delayMicroseconds(5);
  digitalWrite(scl, HIGH); delayMicroseconds(5);
  digitalWrite(sda, HIGH); delayMicroseconds(5);
  bool released = digitalRead(sda) == HIGH;
  bus.begin(sda, scl, I2C_FREQ);
  Serial.printf("[I2C] Recovery on SDA=%d %s\n", sda, released ? "succeeded" : "FAILED (SDA still low)");
}

void readModuleInfo(TwoWire &bus, Module &m) {
  bus.beginTransmission(m.address);
  bus.write(REG_TYPE);
  bus.endTransmission(false);
  bus.requestFrom(m.address, (uint8_t)1);
  m.type = bus.available() ? bus.read() : MODULE_UNKNOWN;

  bus.beginTransmission(m.address);
  bus.write(REG_LABEL);
  bus.endTransmission(false);
  bus.requestFrom(m.address, (uint8_t)15);
  int li = 0;
  while (bus.available() && li < 15) {
    char c = (char)bus.read();
    // Labels come from module firmware and end up on the LCD, in JSON and in the web
    // UI — keep them to printable ASCII.
    if (c >= 0x20 && c < 0x7F) m.label[li++] = c;
  }
  m.label[li] = '\0';
  if (li == 0) {
    switch (m.type) {
      case MODULE_KNOB_SLIDER: strcpy(m.label, "K+Slide"); break;
      case MODULE_BUTTONS:     strcpy(m.label, "Buttons"); break;
      default:                 strcpy(m.label, "Unknown"); break;
    }
  }
}

// Addresses the next enabled-but-unaddressed module (if any) as position `pos`.
bool addNextModule(TwoWire &bus, Module *mods, int pos, uint8_t base) {
  bus.beginTransmission(MODULE_DEFAULT_ADDR);
  if (bus.endTransmission() != 0) return false;            // nobody waiting

  uint8_t addr = base + pos;
  bus.beginTransmission(MODULE_DEFAULT_ADDR);
  bus.write(CMD_SET_ADDR);
  bus.write(addr);
  if (bus.endTransmission() != 0) return false;
  delay(2);                                                // let it re-init its slave address

  bus.beginTransmission(addr);
  if (bus.endTransmission() != 0) {
    Serial.printf("[MOD] Module at pos %d did not take address 0x%02X\n", pos, addr);
    return false;
  }
  clearModule(mods[pos]);
  mods[pos].present = true;
  mods[pos].address = addr;
  readModuleInfo(bus, mods[pos]);
  Serial.printf("[MOD] %s pos=%d addr=0x%02X\n", mods[pos].label, pos, addr);
  displayDirty = true;
  return true;
}

// Full (re-)enumeration of one chain.
void assignAddresses(int addrPin, TwoWire &bus, int sda, int scl, Module *mods) {
  (void)sda; (void)scl;
  uint8_t base = chainBaseAddress(addrPin);
  for (int i = 0; i < 3; i++) clearModule(mods[i]);

  digitalWrite(addrPin, LOW);  delay(5);   // reset the whole chain
  digitalWrite(addrPin, HIGH); delay(5);   // enable position 1
  for (int pos = 0; pos < 3; pos++) {
    if (!addNextModule(bus, mods, pos, base)) break;
    delay(5);                              // next module powers its slave up
  }
  displayDirty = true;
}

int countPresent(Module *mods) {
  int n = 0;
  for (int i = 0; i < 3; i++) if (mods[i].present) n++;
  return n;
}

// Bug fix: hot-plug detection didn't exist — only modules that were present at boot (or
// at the last manual rescan) were ever pinged, so a newly attached module was invisible
// until someone pressed "Rescan".
void hotplugScan(int addrPin, TwoWire &bus, Module *mods) {
  int n = countPresent(mods);
  if (n >= 3) return;
  addNextModule(bus, mods, n, chainBaseAddress(addrPin));
}

void pingSide(TwoWire &bus, int sda, int scl, int addrPin, Module *mods,
              uint32_t &recoveries, unsigned long &lastOk, const char *name) {
  int failed = 0;
  for (int i = 0; i < 3; i++) {
    if (!mods[i].present) continue;
    bus.beginTransmission(mods[i].address);
    if (bus.endTransmission() != 0) {
      mods[i].present = false;
      failed++;
      Serial.printf("[PING] %s%d lost\n", name, i + 1);
    }
  }
  if (failed == 0) { lastOk = millis(); return; }

  // Only run the recovery sequence when the bus is ACTUALLY stuck (SDA held low).
  // Previously "every module failed this tick" was treated as a lockup, which also
  // fired (and inflated the recovery counter) on an ordinary unplug of the last module.
  if (sdaStuckLow(sda)) {
    Serial.printf("[I2C] %s bus stuck (SDA low) - recovering\n", name);
    recoverI2CBus(bus, sda, scl);
    recoveries++;
  }
  // Any loss changes the chain (everything downstream of a removed module lost power
  // too), so re-enumerate the whole side to keep addresses position-based.
  assignAddresses(addrPin, bus, sda, scl, mods);
  displayDirty = true;
}

void pingModules() {
  pingSide(WireLeft,  SDA_LEFT,  SCL_LEFT,  ADDR_LEFT,  leftModules,
           busRecoveriesLeft,  lastHeartbeatOkLeft,  "L");
  pingSide(WireRight, SDA_RIGHT, SCL_RIGHT, ADDR_RIGHT, rightModules,
           busRecoveriesRight, lastHeartbeatOkRight, "R");
}

// Each fader gets its own MIDI CC on channel 1, chosen from the ranges the MIDI spec
// leaves undefined (20-31 and 102-119) so they never collide with mod wheel, volume,
// sustain etc. Left chain: CC 20-31, right chain: CC 102-113.
uint8_t faderMidiCC(uint8_t moduleAddress, uint8_t ctrlId) {
  bool    left = moduleAddress < 0x20;
  uint8_t pos  = moduleAddress - (left ? 0x10 : 0x20);
  return (left ? 20 : 102) + pos * 4 + (ctrlId & 0x03);
}

void pollModuleData(TwoWire &bus, Module *mods) {
  for (int i = 0; i < 3; i++) {
    if (!mods[i].present) continue;
    bus.beginTransmission(mods[i].address);
    bus.write(REG_EVENT);
    if (bus.endTransmission(false) != 0) continue;
    bus.requestFrom(mods[i].address, (uint8_t)4);
    if (bus.available() < 4) continue;

    uint8_t evtType  = bus.read();
    uint8_t ctrlId   = bus.read();
    int8_t  delta    = (int8_t)bus.read();
    uint8_t value    = bus.read();
    if (evtType == 0) continue;
    wakeScreen();   // module controls always act; this just lights the screen up

    uint8_t fireEvt = evtType;  // what we actually match mappings against

    if (evtType == EVT_ENC_TURN || evtType == EVT_ENC_HOLD_TURN) {
      if (delta == 0) continue;
      if (ctrlId < 4)
        mods[i].encValues[ctrlId] = constrain(mods[i].encValues[ctrlId] + delta, 0, 100);
      // Derive a direction-specific event type from the signed delta before matching,
      // so "volume up" and "volume down" can live on one knob.
      bool cw = (delta > 0);
      if (evtType == EVT_ENC_TURN) fireEvt = cw ? EVT_ENC_CW      : EVT_ENC_CCW;
      else                         fireEvt = cw ? EVT_ENC_HOLD_CW : EVT_ENC_HOLD_CCW;
    } else if (evtType == EVT_FADER) {
      // Faders are absolute — they go out as MIDI CC, never as keystrokes (firing a
      // key macro on every fader tick just spammed the host).
      if (ctrlId < 4 && mods[i].faderValues[ctrlId] != value) {
        mods[i].faderValues[ctrlId] = value;
        MIDI.controlChange(faderMidiCC(mods[i].address, ctrlId), value >> 1, 1);
      }
      continue;
    }

    fireMappingForSource(mods[i].address, ctrlId, fireEvt);
  }
}

void IRAM_ATTR onIntLeft()  { intLeftFlag  = true; }
void IRAM_ATTR onIntRight() { intRightFlag = true; }

// ============================================================
//  INPUT
// ============================================================

// Every physical input calls this. It restarts the screen saver's clock, and brings a
// dimmed or switched-off OLED back. Returns true if the screen was OFF: the brain's
// encoder then does nothing else, because on a dark screen you can't see which profile a
// turn picks or which menu a click opens. The buttons and module controls are shortcut
// keys, so they always do their job and ignore the return value.
bool wakeScreen() {
  lastInputAt = millis();
#if DISPLAY_KIND == DISPLAY_SH1106_SPI
  if (screenPower == SCREEN_ON) return false;
  bool wasOff = (screenPower == SCREEN_OFF);
  if (wasOff) lcd.setOff(false);
  lcd.setDim(false);
  screenPower  = SCREEN_ON;
  displayDirty = true;
  return wasOff;
#else
  return false;           // the LCD doesn't burn in; it stays on
#endif
}

void updateScreenSaver() {
#if DISPLAY_KIND == DISPLAY_SH1106_SPI
  if (!startupDone || !lcdOk) return;
  unsigned long idle = millis() - lastInputAt;
  if (screenPower == SCREEN_ON && idle > SCREEN_DIM_MS) {
    lcd.setDim(true);
    screenPower = SCREEN_DIM;
  } else if (screenPower == SCREEN_DIM && idle > SCREEN_OFF_MS) {
    lcd.setOff(true);
    screenPower = SCREEN_OFF;
    if (currentScreen != SCR_HOME) goToScreen(SCR_HOME);   // wake up on the home screen
  }
#endif
}

// Shared by both the encoder and the right-button "next" action so navigation bounds
// are always screen-aware. Previously the right button used a hardcoded max of 20
// regardless of which screen was active — harmless on some screens, but on SCR_WIFI
// (which only has 2 pages) it meant you could page forward but never wrap back to
// page 0 without leaving the screen entirely.
void navigateScreen(int dir) {
  switch (currentScreen) {
    case SCR_HOME:
      // Bug fix: this used to change activeProfile without ever persisting it, so the
      // README's "last active profile is restored on power-up" was false for the most
      // common way of switching. Persisted after a short debounce.
      setActiveProfile((activeProfile + dir + profileCount) % profileCount, false);
      break;
    case SCR_MENU:
      menuIndex    = (menuIndex + dir + MENU_COUNT) % MENU_COUNT;
      displayDirty = true;
      break;
    case SCR_PROFILES:
      menuIndex    = (menuIndex + dir + profileCount) % profileCount;
      displayDirty = true;
      break;
    case SCR_MAPPINGS:
    case SCR_MAPPING_DETAIL: {
      int total = activeMappingCount();
      if (total > 0) mappingIndex = (mappingIndex + dir + total) % total;
      displayDirty = true;
      break;
    }
    case SCR_MODULES:
      menuIndex    = (menuIndex + dir + 6) % 6;  // L1..L3, R1..R3
      displayDirty = true;
      break;
    case SCR_WIFI:
      menuIndex    = (menuIndex + dir + 3) % 3;  // status, address, pairing code
      displayDirty = true;
      break;
    default:
      break;
  }
}

// Counts quadrature steps, but only turns them into clicks when the knob comes to rest
// (CLK and DT both open = 0b11; with 2 steps per detent, 0b00 is a rest too), the same way
// as the modules. Contact bounce cancels out on the way, so a click can't count twice, and
// the count can't drift out of line with the detents.
static const int8_t ENC_QDEC[16] = { 0, -1, 1, 0,  1, 0, 0, -1,  -1, 0, 0, 1,  0, 1, -1, 0 };

void readEncoder() {
  static bool    started = false;
  static uint8_t prev    = 0b11;
  static int     accum   = 0;
  uint8_t state = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  if (!started) { started = true; prev = state; return; }
  if (state == prev) return;

  accum -= ENC_QDEC[(prev << 2) | state];   // negated so 11 -> 10 counts clockwise, as before
  prev = state;
  bool atRest = (state == 0b11) || (ENC_STEPS_PER_DETENT == 2 && state == 0b00);
  if (!atRest) return;

  const int half = ENC_STEPS_PER_DETENT / 2;
  int steps = accum >= 0 ?  (accum + half) / ENC_STEPS_PER_DETENT
                         : -((-accum + half) / ENC_STEPS_PER_DETENT);
  accum = 0;
  if (ENC_REVERSE) steps = -steps;
  int dir = steps > 0 ? 1 : -1;
  for (int i = abs(steps); i > 0; i--)
    if (!wakeScreen()) navigateScreen(dir);   // the first turn on a dark screen only wakes it
}

void goToScreen(Screen s) {
  prevScreen    = currentScreen;
  currentScreen = s;
  menuIndex     = 0;
  lcdNeedsClear = true;
  displayDirty  = true;
}

void readButtons() {
  unsigned long now = millis();

  // ── Encoder button ────────────────────────────────────────
  bool encRaw = !digitalRead(ENC_SW);
  if (encRaw != encBtnLast) { encBtnTime = now; encBtnLast = encRaw; }
  if ((now - encBtnTime) > DEBOUNCE_MS) {
    if (encRaw != encBtnState) {
      encBtnState = encRaw;
      if (encBtnState) {
        // A press that only wakes the screen is marked as used up, so neither its
        // release (short click) nor holding it (long press) does anything else.
        encLongFired = wakeScreen();
      } else {
        if (!encLongFired) {
          // Short click — context action
          switch (currentScreen) {
            case SCR_HOME:
              goToScreen(SCR_MENU);
              break;
            case SCR_MENU:
              switch (menuIndex) {
                case 0: goToScreen(SCR_PROFILES); menuIndex = activeProfile; break;
                case 1: goToScreen(SCR_MAPPINGS); mappingIndex = 0;          break;
                case 2: goToScreen(SCR_MODULES);  break;  // was wired to About by mistake
                case 3: goToScreen(SCR_WIFI);     break;
                case 4: goToScreen(SCR_ABOUT);    break;
              }
              break;
            case SCR_PROFILES:
              setActiveProfile(menuIndex, true);   // only the index changed — no need
              goToScreen(SCR_HOME);                // to rewrite every profile blob
              break;
            case SCR_MAPPINGS:
              goToScreen(SCR_MAPPING_DETAIL);
              break;
            default:
              goToScreen(SCR_HOME);
              break;
          }
        }
      }
    }
    // Long press → fire brain encoder macro OR go home
    if (encBtnState && !encLongFired && (now - encBtnTime) > LONG_PRESS_MS) {
      encLongFired = true;
      if (currentScreen == SCR_HOME) {
        // Long press on home fires the brain encoder click macro
        fireMappingForSource(SRC_BRAIN_ENC_CLICK, 0, 0);
      } else {
        goToScreen(SCR_HOME);
      }
    }
  }

  // ── Left button ───────────────────────────────────────────
  bool lRaw = !digitalRead(BTN_LEFT);
  if (lRaw != btnLLast) { btnLTime = now; btnLLast = lRaw; }
  if ((now - btnLTime) > DEBOUNCE_MS && lRaw != btnLState) {
    btnLState = lRaw;
    if (btnLState) {
      wakeScreen();
      if (currentScreen == SCR_HOME) {
        // Short click on home fires left button macro
        fireMappingForSource(SRC_BRAIN_BTN_LEFT, 0, 0);
      } else {
        goToScreen(SCR_HOME);
      }
    }
  }

  // ── Right button ──────────────────────────────────────────
  bool rRaw = !digitalRead(BTN_RIGHT);
  if (rRaw != btnRLast) { btnRTime = now; btnRLast = rRaw; }
  if ((now - btnRTime) > DEBOUNCE_MS && rRaw != btnRState) {
    btnRState = rRaw;
    if (btnRState) {
      wakeScreen();
      if (currentScreen == SCR_HOME) {
        // Short click on home fires right button macro
        fireMappingForSource(SRC_BRAIN_BTN_RIGHT, 0, 0);
      } else {
        // In menus, right goes forward/next — same screen-aware logic as the encoder
        navigateScreen(1);
      }
    }
  }
}

// ============================================================
//  LCD DISPLAY
// ============================================================

// Helper: print exactly n chars, padding with spaces
void lcdPrint(const char *str, int maxLen) {
  int len = strlen(str);
  for (int i = 0; i < maxLen; i++) {
    if (i < len) lcd.print(str[i]);
    else         lcd.print(' ');
  }
}

void drawStartup() {
  lcd.setCursor(0, 0);
  lcdPrint("  CLIQMOD v" FW_VERSION, 16);
  lcd.setCursor(0, 1);
  lcd.print("Starting");
  for (int i = 0; i < min(startupDots, 8); i++) lcd.print('.');
  for (int i = startupDots; i < 8; i++) lcd.print(' ');
}

void drawHome() {
  // Row 0: profile name centered with arrows
  lcd.setCursor(0, 0);
  lcd.write(C_RIGHT);
  lcd.print(' ');
  // Center profile name in 12 chars
  char name[13];
  strncpy(name, profiles[activeProfile].name, 12);
  name[12] = '\0';
  int pad  = (12 - strlen(name)) / 2;
  for (int i = 0; i < pad; i++) lcd.print(' ');
  lcd.print(name);
  for (int i = pad + strlen(name); i < 12; i++) lcd.print(' ');
  lcd.print(' ');
  lcd.write(C_RIGHT);

  // Row 1: module slots + profile index
  lcd.setCursor(0, 1);
  if (lastEventLabel.length() > 0 &&
      (millis() - lastEventTime) < EVENT_DISPLAY_MS) {
    lcdPrint(lastEventLabel.c_str(), 16);
  } else {
    lcd.print("L:");
    for (int i = 0; i < 3; i++) lcd.write(leftModules[i].present  ? C_FULL : C_EMPTY);
    lcd.print(" R:");
    for (int i = 0; i < 3; i++) lcd.write(rightModules[i].present ? C_FULL : C_EMPTY);
    char pnum[32]; snprintf(pnum, sizeof(pnum), " %d/%d", activeProfile + 1, profileCount);
    lcdPrint(pnum, 5);
  }
}

// NOTE on the snprintf()s below: the old code used sprintf() into buffers that were too
// small (the compiler flagged five of them with -Wformat-overflow). The worst one copied a
// profile name of up to 19 chars into a 13-byte stack buffer via "%-12s" — "%-12s" pads
// to 12 but never truncates. Every LCD string is now bounded by its buffer.

void drawMenu() {
  lcd.setCursor(0, 0);
  lcdPrint("-- MENU --", 16);
  lcd.setCursor(0, 1);
  lcd.write(C_RIGHT);
  lcd.print(' ');
  lcdPrint(menuItems[menuIndex], 11);
  char idx[32]; snprintf(idx, sizeof(idx), "%d/%d", menuIndex + 1, MENU_COUNT);
  lcd.setCursor(13, 1);
  lcdPrint(idx, 3);
}

void drawProfiles() {
  lcd.setCursor(0, 0);
  lcdPrint("SELECT PROFILE", 16);
  lcd.setCursor(0, 1);
  if (menuIndex == activeProfile) lcd.write(C_CHECK);
  else                            lcd.write(C_RIGHT);
  lcd.print(' ');
  lcdPrint(profiles[menuIndex].name, 11);   // lcdPrint truncates; no temp buffer needed
  char idx[32]; snprintf(idx, sizeof(idx), "%d/%d", menuIndex + 1, profileCount);
  lcd.setCursor(13, 1);
  lcdPrint(idx, 3);
}

// Count active mappings
int activeMappingCount() {
  int n = 0;
  for (int i = 0; i < MAX_MAPPINGS; i++)
    if (profiles[activeProfile].mappings[i].active) n++;
  return n;
}

// Get Nth active mapping index
int nthActiveMapping(int n) {
  int count = 0;
  for (int i = 0; i < MAX_MAPPINGS; i++) {
    if (profiles[activeProfile].mappings[i].active) {
      if (count == n) return i;
      count++;
    }
  }
  return -1;
}

void drawMappings() {
  int total = activeMappingCount();
  lcd.setCursor(0, 0);
  char hdr[32]; snprintf(hdr, sizeof(hdr), "MAPPINGS [%d]", total);
  lcdPrint(hdr, 16);

  lcd.setCursor(0, 1);
  if (total == 0) {
    lcdPrint("None configured", 16);
    return;
  }
  if (mappingIndex >= total) mappingIndex = total - 1;   // a save may have removed some
  int idx = nthActiveMapping(mappingIndex);
  if (idx < 0) return;
  Mapping &m = profiles[activeProfile].mappings[idx];
  lcd.write(C_RIGHT);
  lcd.print(' ');
  char num[32]; snprintf(num, sizeof(num), "%d/%d", mappingIndex + 1, total);
  int numLen = strlen(num);                 // up to "48/48" = 5 chars
  lcdPrint(m.label, 14 - numLen - 1);
  lcd.setCursor(16 - numLen, 1);
  lcdPrint(num, numLen);
}

void drawMappingDetail() {
  int total = activeMappingCount();
  int idx   = (total > 0) ? nthActiveMapping(min(mappingIndex, total - 1)) : -1;
  if (idx < 0) {
    lcd.setCursor(0, 0); lcdPrint("No mapping here", 16);
    lcd.setCursor(0, 1); lcdPrint("Hold=back", 16);
    return;
  }
  Mapping &m = profiles[activeProfile].mappings[idx];
  lcd.setCursor(0, 0);
  lcdPrint(m.label, 16);
  lcd.setCursor(0, 1);

  char src[17];
  if      (m.source == SRC_BRAIN_ENC_CLICK) safeCopy(src, "Brain Enc Hold", sizeof(src));
  else if (m.source == SRC_BRAIN_BTN_LEFT)  safeCopy(src, "Brain Btn Left", sizeof(src));
  else if (m.source == SRC_BRAIN_BTN_RIGHT) safeCopy(src, "Brain Btn Right", sizeof(src));
  else snprintf(src, sizeof(src), "Mod 0x%02X c%d", m.source, m.controlId);
  lcdPrint(src, 16);
}

void drawModules() {
  bool left = menuIndex < 3;
  int  pos  = menuIndex % 3;
  Module &m = left ? leftModules[pos] : rightModules[pos];
  char r0[17];
  if (m.present) snprintf(r0, sizeof(r0), "Port %c%d  0x%02X", left ? 'L' : 'R', pos + 1, m.address);
  else           snprintf(r0, sizeof(r0), "Port %c%d", left ? 'L' : 'R', pos + 1);
  lcd.setCursor(0, 0); lcdPrint(r0, 16);
  lcd.setCursor(0, 1); lcdPrint(m.present ? m.label : "Empty", 16);
}

void drawWifi() {
  char r0[48], r1[48];   // oversized on purpose; lcdPrint() clips to 16 columns
  if (menuIndex == 2) {
    // Needed by the web UI / phone app to talk to the API — see the SECURITY section.
    lcd.setCursor(0, 0); lcdPrint("Pairing code:", 16);
    lcd.setCursor(0, 1); lcdPrint(pairingCode.c_str(), 16);
    return;
  }
  if (!isAPMode && wifiConnected) {
    if (menuIndex == 0) {
      lcd.setCursor(0, 0); lcdPrint(currentSTASSID.c_str(), 16);   // SSIDs can be 32 chars
      lcd.setCursor(0, 1); lcdPrint("Connected", 16);
    } else {
      snprintf(r1, sizeof(r1), "%s", WiFi.localIP().toString().c_str());
      lcd.setCursor(0, 0); lcdPrint(MDNS_HOSTNAME ".local", 16);
      lcd.setCursor(0, 1); lcdPrint(r1, 16);
    }
  } else {
    if (menuIndex == 0) {
      snprintf(r0, sizeof(r0), "WiFi: %s", AP_SSID);
      snprintf(r1, sizeof(r1), "Pass: %s", apPassword.c_str());
      lcd.setCursor(0, 0); lcdPrint(r0, 16);
      lcd.setCursor(0, 1); lcdPrint(r1, 16);
    } else {
      lcd.setCursor(0, 0); lcdPrint("Open browser:", 16);
      lcd.setCursor(0, 1); lcdPrint("192.168.4.1", 16);
    }
  }
}

void drawAbout() {
  lcd.setCursor(0, 0);
  char r0[17]; snprintf(r0, sizeof(r0), "CLIQMOD v%s", FW_VERSION);
  lcdPrint(r0, 16);
  lcd.setCursor(0, 1);
  char r1[17]; snprintf(r1, sizeof(r1), "L:%d R:%d Prof:%d",
                        countPresent(leftModules), countPresent(rightModules), profileCount);
  lcdPrint(r1, 16);
}

void setupLcdChars() {
  lcd.backlight();
  lcd.createChar(C_RIGHT, charRight);
  lcd.createChar(C_FULL,  charFull);
  lcd.createChar(C_EMPTY, charEmpty);
  lcd.createChar(C_CHECK, charCheck);
}

// Probes for the LCD. Called at boot and then every LCD_RETRY_MS while none is found, so
// a display plugged in later starts working without a reboot — and while there is none,
// draw calls are skipped instead of hammering the shared left bus with failed writes.
void probeLcd() {
  static bool reportedMissing = false;
  lastLcdProbe = millis();
  int st = lcd.begin(LCD_COLS, LCD_ROWS);
  if (st == 0) {
    Serial.println("[" DISPLAY_NAME "] Ready");
    lcdOk = true;
    reportedMissing = false;
    setupLcdChars();
    lcdNeedsClear = true;
    displayDirty  = true;
  } else {
    lcdOk = false;
    if (!reportedMissing) {
      Serial.printf("[" DISPLAY_NAME "] Not found (status %d) - running headless, will keep checking\n", st);
      reportedMissing = true;
    }
  }
}

void updateDisplay() {
  if (!lcdOk) {
    if (millis() - lastLcdProbe > LCD_RETRY_MS) probeLcd();
    return;
  }
  if (!displayDirty) return;
  unsigned long now = millis();
  if ((now - lastDisplayUpdate) < DISPLAY_PERIOD) return;
  lastDisplayUpdate = millis();
  displayDirty = false;

  if (lcdNeedsClear) {
    lcd.clear();
    lcdNeedsClear = false;
    delay(5);
  }

  if (!startupDone) drawStartup();
  else switch (currentScreen) {
    case SCR_HOME:           drawHome();          break;
    case SCR_MENU:           drawMenu();          break;
    case SCR_PROFILES:       drawProfiles();      break;
    case SCR_MAPPINGS:       drawMappings();      break;
    case SCR_MAPPING_DETAIL: drawMappingDetail(); break;
    case SCR_MODULES:        drawModules();       break;
    case SCR_WIFI:           drawWifi();          break;
    case SCR_ABOUT:          drawAbout();         break;
  }

#if DISPLAY_KIND == DISPLAY_SH1106_SPI
  lcd.show();   // the LCD shows characters as they're written; the OLED needs a repaint
#endif
}

// ============================================================
//  WEB SERVER
// ============================================================

// Helper: modifier byte → string like "CTRL+SHIFT"
String modToString(uint8_t mod) {
  String s = "";
  if (mod & MOD_CTRL)  { if (s.length()) s += "+"; s += "CTRL";  }
  if (mod & MOD_SHIFT) { if (s.length()) s += "+"; s += "SHIFT"; }
  if (mod & MOD_ALT)   { if (s.length()) s += "+"; s += "ALT";   }
  if (mod & MOD_GUI)   { if (s.length()) s += "+"; s += "GUI";   }
  return s;
}

// Helper: HIDAction → keycombo string like "CTRL+Z". Must round-trip through
// parseKeyCombo(), because clients save by re-sending everything they were given.
String actionToComboString(HIDAction &a) {
  if (a.type == ACTION_STRING)    return String(a.str);
  if (a.type == ACTION_COMPANION) return String(a.str);
  if (a.type == ACTION_NONE)      return "";
  String s = modToString(a.modifier);
  if (a.keycode == 0) return s;   // modifier-only, e.g. "GUI"
  String key = keyNameFromCode(a.keycode);
  if (key.length() == 0 && a.keycode > 32 && a.keycode < 127) key = String((char)toupper(a.keycode));
  if (key.length()) {
    if (s.length()) s += "+";
    s += key;
  }
  return s;
}

String sourceToString(uint8_t src) {
  if (src == SRC_BRAIN_ENC_CLICK) return "Brain Enc Hold";
  if (src == SRC_BRAIN_BTN_LEFT)  return "Brain Btn Left";
  if (src == SRC_BRAIN_BTN_RIGHT) return "Brain Btn Right";
  char buf[16]; snprintf(buf, sizeof(buf), "Module 0x%02X", src);
  return String(buf);
}

String moduleTypeToString(uint8_t t) {
  switch (t) {
    case MODULE_KNOB_SLIDER: return "knob_slider";
    case MODULE_BUTTONS:     return "buttons";
    default:                 return "unknown";
  }
}

String eventTypeToString(uint8_t e) {
  switch (e) {
    case EVT_ENC_TURN:      return "enc_turn";
    case EVT_ENC_CLICK:     return "enc_click";
    case EVT_ENC_HOLD_TURN: return "enc_hold_turn";
    case EVT_FADER:         return "fader";
    case EVT_BUTTON:        return "button";
    case EVT_ENC_CW:        return "enc_cw";
    case EVT_ENC_CCW:       return "enc_ccw";
    case EVT_ENC_HOLD_CW:   return "enc_hold_cw";
    case EVT_ENC_HOLD_CCW:  return "enc_hold_ccw";
    default:                return "none";
  }
}

void writeModuleJson(JsonArray modArr, Module *mods, const char *side) {
  for (int i = 0; i < 3; i++) {
    Module &mod = mods[i];
    JsonObject m = modArr.add<JsonObject>();
    m["present"] = mod.present;
    m["label"]   = mod.present ? mod.label : "";
    m["side"]    = side;
    m["pos"]     = i + 1;
    m["address"] = mod.present ? mod.address : 0;
    m["type"]    = mod.present ? moduleTypeToString(mod.type) : "unknown";

    if (mod.present && mod.type == MODULE_KNOB_SLIDER) {
      JsonArray enc = m["encValues"].to<JsonArray>();
      JsonArray fad = m["faderValues"].to<JsonArray>();
      JsonArray cc  = m["faderMidiCC"].to<JsonArray>();
      for (int k = 0; k < 4; k++) { enc.add(mod.encValues[k]); fad.add(mod.faderValues[k]); }
      for (int k = 0; k < 2; k++) cc.add(faderMidiCC(mod.address, k));
    }
  }
}

String buildStateJson() {
  // ArduinoJson 7's JsonDocument grows on the heap as needed (the old fixed-capacity
  // DynamicJsonDocument and the long comment about sizing it no longer apply).
  JsonDocument doc;
  doc["activeProfile"] = activeProfile;
  doc["firmware"]      = FW_VERSION;
  doc["storageOk"]     = profilesStorageOk;

  JsonObject net = doc["network"].to<JsonObject>();
  net["mode"]      = isAPMode ? "ap" : "sta";
  net["connected"] = wifiConnected;
  net["ssid"]      = isAPMode ? String(AP_SSID) : currentSTASSID;
  net["ip"]        = currentIP();
  net["hostname"]  = String(MDNS_HOSTNAME) + ".local";
  net["lastError"] = lastWifiError;

  JsonArray profArr = doc["profiles"].to<JsonArray>();
  for (int i = 0; i < profileCount; i++) {
    JsonObject p = profArr.add<JsonObject>();
    p["name"] = profiles[i].name;
    JsonArray maps = p["mappings"].to<JsonArray>();
    for (int j = 0; j < MAX_MAPPINGS; j++) {
      Mapping &m = profiles[i].mappings[j];
      if (!m.active) continue;
      JsonObject mo = maps.add<JsonObject>();
      mo["id"]        = j;
      mo["label"]     = m.label;
      mo["source"]    = sourceToString(m.source);
      mo["srcCode"]   = m.source;
      mo["controlId"] = m.controlId;
      mo["eventType"] = m.eventType;
      mo["eventTypeLabel"] = eventTypeToString(m.eventType);
      mo["keycombo"]  = actionToComboString(m.action);
      mo["isString"]     = (m.action.type == ACTION_STRING);
      mo["isCompanion"]  = (m.action.type == ACTION_COMPANION);
      mo["companionSubtype"] = (m.action.type == ACTION_COMPANION)
                                  ? companionSubtypeToString(m.action.modifier) : String("");
    }
  }

  JsonArray modArr = doc["modules"].to<JsonArray>();
  writeModuleJson(modArr, leftModules,  "L");
  writeModuleJson(modArr, rightModules, "R");

  JsonObject diag = doc["diagnostics"].to<JsonObject>();
  diag["uptimeMs"] = millis();
  // Heap stats: a healthy freeHeap alongside a shrinking largestFreeBlock is the
  // tell-tale signature of fragmentation from the per-request JSON allocations.
  diag["freeHeap"]         = ESP.getFreeHeap();
  diag["minFreeHeap"]      = ESP.getMinFreeHeap();
  diag["largestFreeBlock"] = ESP.getMaxAllocHeap();
  // NOTE: powerBudgetMax is a module COUNT and only meaningful with the RGB current
  // limit described in the README — USB can't feed several modules at full white.
  JsonObject diagL = diag["left"].to<JsonObject>();
  diagL["busRecoveries"]      = busRecoveriesLeft;
  diagL["lastHeartbeatAgoMs"] = millis() - lastHeartbeatOkLeft;
  diagL["modulesConnected"]   = countPresent(leftModules);
  diagL["powerBudgetMax"]     = POWER_BUDGET_MAX_PER_SIDE;
  JsonObject diagR = diag["right"].to<JsonObject>();
  diagR["busRecoveries"]      = busRecoveriesRight;
  diagR["lastHeartbeatAgoMs"] = millis() - lastHeartbeatOkRight;
  diagR["modulesConnected"]   = countPresent(rightModules);
  diagR["powerBudgetMax"]     = POWER_BUDGET_MAX_PER_SIDE;

  String out; serializeJson(doc, out); return out;
}

// Enumerates every mappable (source, controlId, eventType) combination available right
// now, given which modules are actually connected. Faders are deliberately absent:
// they're absolute controls and go out as USB-MIDI CC (see faderMidiCC()), not as
// key mappings.
String buildSourcesJson() {
  JsonDocument doc;
  JsonArray arr = doc["sources"].to<JsonArray>();

  auto addSource = [&](uint8_t src, uint8_t ctrl, uint8_t evt, const String &label) {
    JsonObject o = arr.add<JsonObject>();
    o["srcCode"]        = src;
    o["controlId"]      = ctrl;
    o["eventType"]      = evt;
    o["eventTypeLabel"] = eventTypeToString(evt);
    o["label"]          = label;
  };

  addSource(SRC_BRAIN_ENC_CLICK, 0, 0, "Brain Enc Hold");
  addSource(SRC_BRAIN_BTN_LEFT,  0, 0, "Brain Btn Left");
  addSource(SRC_BRAIN_BTN_RIGHT, 0, 0, "Brain Btn Right");

  for (int side = 0; side < 2; side++) {
    Module *mods = side == 0 ? leftModules : rightModules;
    const char *sideLabel = side == 0 ? "L" : "R";
    for (int i = 0; i < 3; i++) {
      if (!mods[i].present) continue;
      char prefix[8]; snprintf(prefix, sizeof(prefix), "%s%d", sideLabel, i + 1);
      char lbl[24];

      if (mods[i].type == MODULE_KNOB_SLIDER) {
        for (int ctrl = 0; ctrl < 2; ctrl++) {
          snprintf(lbl, sizeof(lbl), "%s Enc%d CW", prefix, ctrl + 1);
          addSource(mods[i].address, ctrl, EVT_ENC_CW, lbl);
          snprintf(lbl, sizeof(lbl), "%s Enc%d CCW", prefix, ctrl + 1);
          addSource(mods[i].address, ctrl, EVT_ENC_CCW, lbl);
          snprintf(lbl, sizeof(lbl), "%s Enc%d Hold CW", prefix, ctrl + 1);
          addSource(mods[i].address, ctrl, EVT_ENC_HOLD_CW, lbl);
          snprintf(lbl, sizeof(lbl), "%s Enc%d Hold CCW", prefix, ctrl + 1);
          addSource(mods[i].address, ctrl, EVT_ENC_HOLD_CCW, lbl);
          snprintf(lbl, sizeof(lbl), "%s Enc%d Click", prefix, ctrl + 1);
          addSource(mods[i].address, ctrl, EVT_ENC_CLICK, lbl);
        }
      } else if (mods[i].type == MODULE_BUTTONS) {
        for (int ctrl = 0; ctrl < 16; ctrl++) {
          snprintf(lbl, sizeof(lbl), "%s Key%d", prefix, ctrl + 1);
          addSource(mods[i].address, ctrl, EVT_BUTTON, lbl);
        }
      }
    }
  }

  String out; serializeJson(doc, out); return out;
}

// Plain ASCII HTML. Every value that came from the device (profile names, labels, key
// combos, module labels, SSIDs) is HTML-escaped before it touches innerHTML — the old
// page interpolated them raw, so a mapping label like <img src=x onerror=...> ran script.
const char HTML_INDEX[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Cliqmod</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;background:#0f0f0f;color:#e8e8e8;padding:20px;max-width:600px;margin:0 auto}
h1{font-size:22px;font-weight:700;letter-spacing:2px;margin-bottom:2px;color:#fff}
.sub{color:#777;font-size:12px;margin-bottom:24px;letter-spacing:1px}
.card{background:#181818;border:1px solid #252525;border-radius:10px;padding:16px;margin-bottom:14px}
.card-title{font-size:11px;font-weight:600;color:#777;text-transform:uppercase;letter-spacing:1.5px;margin-bottom:12px}
.profile-list{display:flex;flex-wrap:wrap;gap:8px}
.pbtn{padding:7px 14px;border-radius:7px;border:1px solid #2a2a2a;background:#202020;color:#ccc;cursor:pointer;font-size:13px}
.pbtn.active{background:#fff;color:#111;border-color:#fff;font-weight:600}
.module-grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.mod-item{display:flex;align-items:center;gap:8px;padding:8px 10px;border-radius:7px;background:#111;border:1px solid #1e1e1e}
.mod-badge{font-size:11px;font-weight:700;color:#555;min-width:24px}
.mod-badge.on{color:#4ade80}
.mod-name{font-size:12px;color:#888}
.mod-name.on{color:#ccc}
.mapping-item{border:1px solid #1e1e1e;border-radius:8px;padding:12px;margin-bottom:8px;background:#111}
.mapping-header{display:flex;justify-content:space-between;align-items:center;margin-bottom:8px}
.mapping-label{font-size:13px;font-weight:600;color:#e8e8e8}
.mapping-fields{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.field label{display:block;font-size:10px;color:#777;margin-bottom:4px;text-transform:uppercase;letter-spacing:1px}
input,select{width:100%;background:#1a1a1a;border:1px solid #2a2a2a;color:#e8e8e8;border-radius:6px;padding:7px 10px;font-size:13px;outline:none}
input:focus,select:focus{border-color:#555}
.btn{border:none;border-radius:7px;padding:9px 18px;font-size:13px;font-weight:600;cursor:pointer}
.btn-primary{background:#fff;color:#111}
.btn-secondary{background:#1a1a1a;color:#aaa;border:1px solid #2a2a2a}
.btn-danger{background:#2a0a0a;color:#f87171;border:1px solid #3a1a1a}
.btn-small{padding:5px 10px;font-size:12px}
.btn-row{display:flex;gap:8px;margin-top:12px;flex-wrap:wrap}
.src-select{display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;margin-bottom:8px}
.src-btn{padding:6px 8px;border-radius:6px;border:1px solid #2a2a2a;background:#1a1a1a;color:#888;cursor:pointer;font-size:11px;text-align:center}
.src-btn.active{border-color:#4ade80;color:#4ade80;background:#0a1a0a}
.empty-state{color:#666;font-size:13px;padding:16px 0;text-align:center}
.toast{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);background:#fff;color:#111;padding:9px 20px;border-radius:8px;font-weight:600;font-size:13px;display:none;z-index:100;max-width:90%}
.sep{border:none;border-top:1px solid #1e1e1e;margin:12px 0}
.info-row{display:flex;justify-content:space-between;gap:12px;padding:5px 0;font-size:13px;border-bottom:1px solid #1a1a1a}
.info-row:last-child{border-bottom:none}
.info-val{color:#888;text-align:right;word-break:break-all}
.hint{font-size:11px;color:#777;margin-top:8px;line-height:1.5}
.warn{color:#fbbf24}
.hidden{display:none}
</style>
</head>
<body>
<h1>CLIQMOD</h1>
<p class="sub" id="subline">connecting...</p>

<div class="card hidden" id="pairCard">
  <div class="card-title">Pairing code</div>
  <p class="hint" style="margin:0 0 10px">Enter the 6-character code shown on the brain's display (Menu &gt; WiFi, last page),
  in the Mac companion app, or in the serial log. It stops other devices on your network from controlling your computer.</p>
  <div class="mapping-fields">
    <div class="field"><input id="pairInput" maxlength="12" autocapitalize="characters" autocomplete="off" placeholder="e.g. 7KQ2MX"></div>
    <div><button class="btn btn-primary" onclick="submitPairing()">Pair</button></div>
  </div>
</div>

<div id="main" class="hidden">
<div class="card">
  <div class="card-title">Active Profile</div>
  <div class="profile-list" id="profileList"></div>
</div>

<div class="card">
  <div class="card-title">Modules</div>
  <div class="module-grid" id="moduleList"></div>
</div>

<div class="card">
  <div class="card-title">Mappings <span style="color:#444;margin-left:4px" id="profileNameBadge"></span></div>
  <div id="mappingList"></div>
  <div class="btn-row">
    <button class="btn btn-secondary" onclick="addMapping()">+ Add Mapping</button>
    <button class="btn btn-primary"   onclick="saveAll()">Save</button>
    <button class="btn btn-secondary" onclick="rescan()">Rescan Modules</button>
  </div>
  <p class="hint" id="dirtyHint"></p>
</div>

<div class="card">
  <div class="card-title">Network</div>
  <div id="networkPanel"></div>
</div>

<div class="card">
  <div class="card-title">System</div>
  <div id="sysInfo"></div>
</div>
</div>

<div class="toast" id="toast"></div>

<script>
let TOKEN = '';
try { TOKEN = localStorage.getItem('cliqmodToken') || ''; } catch (e) {}
let SOURCES = [];
let state   = null;
let pending = null;   // editable copy of state.profiles
let dirty   = false;  // unsaved edits — polling must not overwrite them
let lastRendered = '';  // what renderMappings() last drew, to skip no-op re-renders
let lastModules  = '';  // module set the source list was built for

const TYPES = [
  ['key','Key combo'], ['text','Type text'],
  ['openApp','Mac: open app'], ['runShortcut','Mac: run Shortcut'], ['runAppleScript','Mac: AppleScript']
];

function esc(s) {
  return String(s == null ? '' : s).replace(/[&<>"']/g,
    c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}

async function api(path, opts) {
  opts = opts || {};
  opts.headers = Object.assign({'X-Cliqmod-Token': TOKEN}, opts.headers || {});
  if (opts.body) opts.headers['Content-Type'] = 'application/json';
  const r = await fetch(path, opts);
  if (r.status === 401) {
    // Forget the bad code so the 4 s poll stops re-sending it — every wrong code counts
    // toward the brain's brute-force lockout.
    TOKEN = '';
    try { localStorage.removeItem('cliqmodToken'); } catch (e) {}
    showPairing();
    throw new Error('unauthorized');
  }
  if (r.status === 429) { toast('Too many wrong codes - wait 30 s'); throw new Error('locked'); }
  return r;
}

function showPairing() {
  document.getElementById('pairCard').classList.remove('hidden');
  document.getElementById('main').classList.add('hidden');
  document.getElementById('subline').textContent = 'pairing required';
}

function submitPairing() {
  TOKEN = document.getElementById('pairInput').value.trim().toUpperCase();
  try { localStorage.setItem('cliqmodToken', TOKEN); } catch (e) {}
  document.getElementById('pairCard').classList.add('hidden');
  load(true);
}

async function loadSources() {
  try { SOURCES = (await (await api('/api/sources')).json()).sources || []; } catch (e) {}
}

async function load(force) {
  try {
    const s = await (await api('/api/state')).json();
    state = s;
    document.getElementById('main').classList.remove('hidden');
    document.getElementById('pairCard').classList.add('hidden');
    // Sources only change when modules come or go — don't re-fetch them every poll.
    const mods = JSON.stringify(s.modules.map(m => [m.present, m.address, m.type]));
    if (force || mods !== lastModules || !SOURCES.length) { lastModules = mods; await loadSources(); }
    // Re-rendering rebuilds every input, so never do it under the user's cursor or
    // when nothing changed (it used to happen on every 4 s poll and stole focus).
    const editing = document.activeElement && document.getElementById('mappingList').contains(document.activeElement);
    const snapshot = JSON.stringify([s.activeProfile, s.profiles, SOURCES.length]);
    if (force || !pending || (!dirty && !editing && snapshot !== lastRendered)) {
      pending = JSON.parse(JSON.stringify(s.profiles));
      dirty = false;
      lastRendered = snapshot;
      renderMappings();
    }
    renderProfiles(); renderModules(); renderSys(); renderNetwork(); renderStatus();
  } catch (e) {
    if (e.message !== 'unauthorized' && e.message !== 'locked')
      document.getElementById('subline').textContent = 'Connection lost';
  }
}

function renderStatus() {
  document.getElementById('subline').textContent =
    'Firmware v' + state.firmware + '  |  ' + state.profiles.length + ' profiles' +
    (state.storageOk === false ? '  |  WARNING: flash storage unavailable, changes will not survive a reboot' : '');
  document.getElementById('dirtyHint').innerHTML = dirty ? '<span class="warn">Unsaved changes</span>' : '';
}

function markDirty() { dirty = true; renderStatus(); }

function renderProfiles() {
  document.getElementById('profileList').innerHTML = state.profiles.map((p, i) =>
    `<button class="pbtn ${i === state.activeProfile ? 'active' : ''}" onclick="setProfile(${i})">${esc(p.name)}</button>`
  ).join('');
  document.getElementById('profileNameBadge').textContent = '- ' + state.profiles[state.activeProfile].name;
}

async function setProfile(i) {
  if (dirty && !confirm('Discard unsaved mapping changes?')) return;
  try {
    await api('/api/profile', {method:'POST', body: JSON.stringify({index:i})});
    toast('Switched to ' + state.profiles[i].name);
    await load(true);
  } catch (e) {}
}

function renderModules() {
  document.getElementById('moduleList').innerHTML = state.modules.map(m =>
    `<div class="mod-item">
      <span class="mod-badge ${m.present ? 'on' : ''}">${esc(m.side)}${esc(m.pos)}</span>
      <span class="mod-name ${m.present ? 'on' : ''}">${m.present ? esc(m.label) : 'Empty'}</span>
    </div>`).join('');
}

function typeOf(m) { return m.isCompanion ? (m.companionSubtype || 'openApp') : (m.isString ? 'text' : 'key'); }

function renderMappings() {
  const maps = pending[state.activeProfile].mappings;
  const el = document.getElementById('mappingList');
  if (!maps.length) { el.innerHTML = '<div class="empty-state">No mappings yet. Add one below.</div>'; renderStatus(); return; }
  el.innerHTML = maps.map((m, i) => {
    const t = typeOf(m);
    const ph = {key:'e.g. CMD+C or CTRL+Z', text:'Text to type (US-layout ASCII)', openApp:'e.g. Spotify',
                runShortcut:'Shortcut name', runAppleScript:'tell application "Finder" to activate'}[t];
    return `<div class="mapping-item">
      <div class="mapping-header">
        <span class="mapping-label">${esc(m.label || 'Unnamed')}</span>
        <button class="btn btn-danger btn-small" onclick="removeMapping(${i})">Remove</button>
      </div>
      <div class="card-title" style="margin-bottom:6px">Source</div>
      <div class="src-select">${SOURCES.map(s =>
        `<div class="src-btn ${isSameSource(m, s) ? 'active' : ''}"
              onclick="setSource(${i},${s.srcCode},${s.controlId},${s.eventType})">${esc(s.label)}</div>`).join('')}
      </div>
      <div class="mapping-fields">
        <div class="field"><label>Label</label>
          <input maxlength="19" value="${esc(m.label)}" placeholder="e.g. Undo" oninput="setField(${i},'label',this.value)"></div>
        <div class="field"><label>Action</label>
          <select onchange="setType(${i},this.value)">${TYPES.map(([v, n]) =>
            `<option value="${v}" ${v === t ? 'selected' : ''}>${n}</option>`).join('')}</select></div>
      </div>
      <div class="field" style="margin-top:8px"><label>${t === 'key' ? 'Key combo' : 'Value'}</label>
        <input maxlength="63" value="${esc(m.keycombo)}" placeholder="${esc(ph)}" oninput="setField(${i},'keycombo',this.value)"></div>
      ${t.startsWith('run') || t === 'openApp' ? '<p class="hint">Needs the Cliqmod companion app on the Mac (AppleScript must also be enabled there).</p>' : ''}
    </div>`;
  }).join('');
  renderStatus();
}

function isSameSource(m, s) {
  return m.srcCode === s.srcCode && (m.controlId || 0) === s.controlId && (m.eventType || 0) === s.eventType;
}

// Bug fix: the old page re-rendered the whole list on every keystroke, which destroyed
// the input being typed in (you could only ever type one character before losing
// focus). Text edits now just update the pending model.
function setField(i, key, value) { pending[state.activeProfile].mappings[i][key] = value; markDirty(); }

function setType(i, t) {
  const m = pending[state.activeProfile].mappings[i];
  m.isString = (t === 'text');
  m.isCompanion = (t === 'openApp' || t === 'runShortcut' || t === 'runAppleScript');
  m.companionSubtype = m.isCompanion ? t : '';
  markDirty(); renderMappings();
}

function setSource(i, srcCode, controlId, eventType) {
  Object.assign(pending[state.activeProfile].mappings[i], {srcCode, controlId, eventType});
  markDirty(); renderMappings();
}

function addMapping() {
  const first = SOURCES[0] || {srcCode:0xF0, controlId:0, eventType:0};
  pending[state.activeProfile].mappings.push({
    label:'', keycombo:'', isString:false, isCompanion:false, companionSubtype:'',
    srcCode:first.srcCode, controlId:first.controlId, eventType:first.eventType
  });
  markDirty(); renderMappings();
  window.scrollTo(0, document.body.scrollHeight);
}

function removeMapping(i) { pending[state.activeProfile].mappings.splice(i, 1); markDirty(); renderMappings(); }

async function saveAll() {
  // `id` is sent back so the brain keeps each mapping in the same slot — the phone
  // app's Deck buttons refer to mappings by id, and the old firmware renumbered every
  // mapping on each save, silently re-pointing those buttons.
  const maps = pending[state.activeProfile].mappings.map(m => ({
    id: (typeof m.id === 'number') ? m.id : -1,
    label: m.label || '', keycombo: m.keycombo || '',
    srcCode: m.srcCode, controlId: m.controlId || 0, eventType: m.eventType || 0,
    isString: !!m.isString, isCompanion: !!m.isCompanion, companionSubtype: m.companionSubtype || ''
  }));
  try {
    const r = await api('/api/mappings', {method:'POST', body: JSON.stringify({profile: state.activeProfile, mappings: maps})});
    const s = await r.json().catch(() => ({}));
    if (r.ok) { toast('Saved'); dirty = false; await load(true); }
    else toast(s.error || 'Save failed');
  } catch (e) {}
}

async function rescan() {
  try { await api('/api/rescan', {method:'POST'}); toast('Rescanning modules...'); setTimeout(() => load(!dirty), 1200); } catch (e) {}
}

function renderSys() {
  const l = state.modules.filter(m => m.side === 'L' && m.present).length;
  const r = state.modules.filter(m => m.side === 'R' && m.present).length;
  document.getElementById('sysInfo').innerHTML = `
    <div class="info-row"><span>Firmware</span><span class="info-val">v${esc(state.firmware)}</span></div>
    <div class="info-row"><span>Profiles</span><span class="info-val">${state.profiles.length}</span></div>
    <div class="info-row"><span>Active Profile</span><span class="info-val">${esc(state.profiles[state.activeProfile].name)}</span></div>
    <div class="info-row"><span>Modules Left</span><span class="info-val">${l} / 3</span></div>
    <div class="info-row"><span>Modules Right</span><span class="info-val">${r} / 3</span></div>
    <div class="info-row"><span>Fader output</span><span class="info-val">USB-MIDI CC, channel 1</span></div>`;
}

function renderNetwork() {
  const net = state.network || {};
  const panel = document.getElementById('networkPanel');
  if (document.activeElement && panel.contains(document.activeElement)) return;  // don't wipe a half-typed password
  if (net.mode === 'sta' && net.connected) {
    panel.innerHTML = `
      <div class="info-row"><span>Status</span><span class="info-val" style="color:#4ade80">Connected</span></div>
      <div class="info-row"><span>Network</span><span class="info-val">${esc(net.ssid)}</span></div>
      <div class="info-row"><span>IP</span><span class="info-val">${esc(net.ip)}</span></div>
      <div class="info-row"><span>Hostname</span><span class="info-val">${esc(net.hostname)}</span></div>
      <div class="btn-row"><button class="btn btn-danger btn-small" onclick="forgetWifi()">Forget This Network</button></div>`;
    return;
  }
  panel.innerHTML = `
    <div class="info-row"><span>Setup AP</span><span class="info-val">${esc(net.ssid || 'Cliqmod')}</span></div>
    <div class="info-row"><span>Setup password</span><span class="info-val">shown on the brain (Menu &gt; WiFi)</span></div>
    <div class="info-row"><span>This page</span><span class="info-val">192.168.4.1</span></div>
    ${net.lastError ? `<div class="info-row"><span style="color:#f87171">${esc(net.lastError)}</span></div>` : ''}
    <hr class="sep">
    <div class="card-title" style="margin-top:4px">Join Your WiFi</div>
    <div class="mapping-fields">
      <div class="field"><label>Network Name</label><input id="wifiSsid" maxlength="32" placeholder="Your home WiFi"></div>
      <div class="field"><label>Password</label><input id="wifiPass" maxlength="63" type="password"></div>
    </div>
    <div class="btn-row"><button class="btn btn-primary" onclick="joinWifi()">Connect</button></div>
    <p class="hint">The brain tries the network and restarts into it if it works. The ESP32 has one radio, so
    the setup AP has to follow the router's channel during the attempt - this page may drop before it can show
    the result. If it does, rejoin your home WiFi and open http://cliqmod.local</p>`;
}

async function joinWifi() {
  const ssid = document.getElementById('wifiSsid').value;
  const password = document.getElementById('wifiPass').value;
  if (!ssid) { toast('Enter a network name'); return; }
  toast('Connecting... this can take up to 15 s');
  try {
    const s = await (await api('/api/wifi/join', {method:'POST', body: JSON.stringify({ssid, password})})).json();
    if (s.ok) toast('Connected! Restarting - open http://cliqmod.local on your home WiFi');
    else { toast(s.error || 'Could not connect'); await load(); }
  } catch (e) {
    if (e.message !== 'unauthorized') toast('Lost connection - if it joined, open http://cliqmod.local on your home WiFi');
  }
}

async function forgetWifi() {
  if (!confirm('Forget this network and restart into setup mode?')) return;
  try { await api('/api/wifi/forget', {method:'POST'}); toast('Forgetting network, restarting...'); } catch (e) {}
}

function toast(msg) {
  const t = document.getElementById('toast');
  t.textContent = msg;
  t.style.display = 'block';
  clearTimeout(t._timer);
  t._timer = setTimeout(() => t.style.display = 'none', 3000);
}

if (TOKEN) load(true); else showPairing();
setInterval(() => { if (TOKEN) load(false); }, 4000);
</script>
</body>
</html>)rawhtml";

// ── API authentication ───────────────────────────────────────
// SECURITY: every /api/ endpoint used to be open to anything that could reach the
// device. That meant (a) any device on the LAN or on the setup AP, and (b) ANY WEB PAGE
// the user visited — a cross-site "simple" POST with a text/plain body skips the CORS
// preflight, and WebServer's arg("plain") reads the body regardless of content type —
// could hit /api/trigger and type keystrokes into the host computer, or fire a
// runAppleScript companion action, i.e. run arbitrary code on the user's Mac.
//
// Now every API call must carry the device's pairing code in a custom header. A custom
// header can't be sent cross-origin without a CORS preflight, which this server never
// approves, and a DNS-rebinding page doesn't know the code.
#define AUTH_HEADER "X-Cliqmod-Token"

// Brute-force brake, tracked PER CLIENT IP: 10 wrong codes within a minute lock that
// client out for 30 s. (A single global lock would let any device on the LAN keep the
// owner's phone and browser locked out indefinitely just by sending wrong codes.)
// With a 31^6 ≈ 887M code space this keeps guessing impractical even across many IPs.
struct AuthSlot { uint32_t ip; uint8_t failures; unsigned long windowStart; unsigned long lockUntil; };
AuthSlot authSlots[8];

AuthSlot &authSlotFor(uint32_t ip, unsigned long now) {
  int victim = 0;
  for (int i = 0; i < 8; i++) {
    if (authSlots[i].ip == ip) return authSlots[i];
    if (authSlots[i].ip == 0) { victim = i; break; }
    if ((long)(authSlots[i].windowStart - authSlots[victim].windowStart) < 0) victim = i;
  }
  authSlots[victim] = { ip, 0, now, 0 };
  return authSlots[victim];
}

bool constantTimeEquals(const String &a, const String &b) {
  if (a.length() != b.length()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.length(); i++) diff |= (uint8_t)(a[i] ^ b[i]);
  return diff == 0;
}

void sendJsonError(int code, const char *msg) {
  JsonDocument d;
  d["ok"]    = false;
  d["error"] = msg;
  String out; serializeJson(d, out);
  server.send(code, "application/json", out);
}

bool requireAuth() {
  unsigned long now = millis();
  AuthSlot &slot = authSlotFor((uint32_t)server.client().remoteIP(), now);
  if (slot.lockUntil != 0 && (long)(now - slot.lockUntil) < 0) {
    sendJsonError(429, "too many wrong pairing codes - wait 30 seconds");
    return false;
  }
  String got = server.header(AUTH_HEADER);
  got.trim();
  got.toUpperCase();
  if (got.length() > 0 && constantTimeEquals(got, pairingCode)) return true;

  // A request with no code at all (e.g. a page that hasn't paired yet) isn't a guess.
  if (got.length() > 0) {
    if (now - slot.windowStart > 60000) { slot.windowStart = now; slot.failures = 0; }
    if (++slot.failures >= 10) {
      slot.lockUntil = now + 30000;
      slot.failures  = 0;
      Serial.printf("[AUTH] Too many wrong pairing codes from %s - locked for 30 s\n",
                    server.client().remoteIP().toString().c_str());
    }
  }
  sendJsonError(401, "pairing code required");
  return false;
}

bool parseBody(JsonDocument &doc) {
  if (!server.hasArg("plain")) { sendJsonError(400, "missing JSON body"); return false; }
  if (deserializeJson(doc, server.arg("plain"))) { sendJsonError(400, "invalid JSON"); return false; }
  return true;
}

void sendOk() { server.send(200, "application/json", "{\"ok\":true}"); }

void sendSaveResult(bool saved) {
  if (saved) sendOk();
  else sendJsonError(500, "applied, but could not be written to flash - it will be lost on reboot");
}

// Fills one stored mapping from a client JSON object. Returns whether it's in use.
bool fillMappingFromJson(Mapping &mp, JsonObject m) {
  const char *label    = m["label"]    | "";
  const char *keycombo = m["keycombo"] | "";
  // Default to 0/0 so old clients that only ever sent brain sources still work —
  // brain mappings always use controlId=0, eventType=0.
  mp.source    = m["srcCode"]   | (uint8_t)SRC_BRAIN_ENC_CLICK;
  mp.controlId = m["controlId"] | (uint8_t)0;
  mp.eventType = m["eventType"] | (uint8_t)0;
  bool isString    = m["isString"]    | false;
  bool isCompanion = m["isCompanion"] | false;
  const char *companionSub = m["companionSubtype"] | "";

  safeCopy(mp.label, label, sizeof(mp.label));
  if (isCompanion) {
    mp.action.type     = ACTION_COMPANION;
    mp.action.modifier = companionSubtypeFromString(String(companionSub));
    mp.action.keycode  = 0;
    safeCopy(mp.action.str, keycombo, sizeof(mp.action.str));
  } else if (isString) {
    mp.action.type     = ACTION_STRING;
    mp.action.modifier = 0;
    mp.action.keycode  = 0;
    safeCopy(mp.action.str, keycombo, sizeof(mp.action.str));
  } else {
    mp.action = parseKeyCombo(keycombo);
  }
  mp.active = (strlen(label) > 0 || strlen(keycombo) > 0);
  return mp.active;
}

void setupWebServer() {
  // WebServer only keeps request headers it was told about in advance.
  const char *headerKeys[] = { AUTH_HEADER };
  server.collectHeaders(headerKeys, 1);

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", HTML_INDEX);
  });

  server.on("/api/state", HTTP_GET, []() {
    if (!requireAuth()) return;
    server.send(200, "application/json", buildStateJson());
  });

  server.on("/api/sources", HTTP_GET, []() {
    if (!requireAuth()) return;
    server.send(200, "application/json", buildSourcesJson());
  });

  server.on("/api/profile", HTTP_POST, []() {
    if (!requireAuth()) return;
    JsonDocument doc;
    if (!parseBody(doc)) return;
    // Bug fix: a missing/garbled index used to fall back to 0 and silently switch to
    // the first profile.
    if (!doc["index"].is<int>()) { sendJsonError(400, "index required"); return; }
    int idx = doc["index"];
    if (idx < 0 || idx >= profileCount) { sendJsonError(400, "no such profile"); return; }
    setActiveProfile(idx, true);
    lcdNeedsClear = true;
    sendOk();
  });

  server.on("/api/mappings", HTTP_POST, []() {
    if (!requireAuth()) return;
    JsonDocument doc;
    if (!parseBody(doc)) return;

    int profIdx = doc["profile"] | activeProfile;
    if (profIdx < 0 || profIdx >= profileCount) { sendJsonError(400, "no such profile"); return; }
    // A body without a mappings array used to be read as "zero mappings" and wiped the
    // whole profile.
    if (!doc["mappings"].is<JsonArray>()) { sendJsonError(400, "mappings array required"); return; }
    JsonArray maps = doc["mappings"].as<JsonArray>();
    if (maps.size() > MAX_MAPPINGS) { sendJsonError(400, "too many mappings (max 48)"); return; }

    // Bug fix: mappings used to be packed into slots 0..n-1 in request order, so their
    // ids (= slot numbers) shifted on every save and the phone's Deck buttons, which
    // refer to mappings by id, started firing the wrong mapping. Entries that carry a
    // valid id now keep their slot; new ones fill the free slots.
    static Mapping newMaps[MAX_MAPPINGS];
    memset(newMaps, 0, sizeof(newMaps));
    bool reserved[MAX_MAPPINGS] = {false};
    bool placed[MAX_MAPPINGS]   = {false};   // indexed by position in the request

    size_t pos = 0;
    for (JsonObject m : maps) {
      int id = m["id"] | -1;
      if (id >= 0 && id < MAX_MAPPINGS && !reserved[id]) {
        reserved[id] = true;
        fillMappingFromJson(newMaps[id], m);
        placed[pos] = true;
      }
      pos++;
    }
    pos = 0;
    int nextFree = 0;
    for (JsonObject m : maps) {
      if (!placed[pos]) {
        while (nextFree < MAX_MAPPINGS && reserved[nextFree]) nextFree++;
        if (nextFree >= MAX_MAPPINGS) break;
        reserved[nextFree] = true;
        fillMappingFromJson(newMaps[nextFree], m);
      }
      pos++;
    }

    memcpy(profiles[profIdx].mappings, newMaps, sizeof(newMaps));
    bool saved = saveProfiles();
    displayDirty  = true;
    lcdNeedsClear = true;
    sendSaveResult(saved);
  });

  // Fires an action immediately, bypassing the source-matching in fireMappingForSource()
  // — that function is designed for physical module interrupts, not for "the app says do
  // this now". Two forms: {mappingId} re-fires a stored mapping of the ACTIVE profile;
  // {keycombo, isString | isCompanion+companionSubtype} fires a one-off action. A
  // client-side "macro" is just several of these calls in a row.
  server.on("/api/trigger", HTTP_POST, []() {
    if (!requireAuth()) return;
    JsonDocument doc;
    if (!parseBody(doc)) return;

    if (doc["mappingId"].is<int>()) {
      int mid = doc["mappingId"];
      if (mid < 0 || mid >= MAX_MAPPINGS || !profiles[activeProfile].mappings[mid].active) {
        sendJsonError(404, "mapping not found");
        return;
      }
      Mapping &m = profiles[activeProfile].mappings[mid];
      executeAction(m.action);
      lastEventLabel = String(m.label);
      lastEventTime  = millis();
      displayDirty   = true;
      sendOk();
      return;
    }

    if (!doc["keycombo"].is<const char *>()) {
      sendJsonError(400, "mappingId or keycombo required");
      return;
    }

    bool        isString     = doc["isString"]    | false;
    bool        isCompanion  = doc["isCompanion"] | false;
    const char *companionSub = doc["companionSubtype"] | "";
    const char *keycombo     = doc["keycombo"]    | "";
    HIDAction   a = {ACTION_NONE, 0, 0, ""};
    if (isCompanion) {
      a.type = ACTION_COMPANION; a.modifier = companionSubtypeFromString(String(companionSub));
      safeCopy(a.str, keycombo, sizeof(a.str));
    } else if (isString) {
      a.type = ACTION_STRING;
      safeCopy(a.str, keycombo, sizeof(a.str));
    } else {
      a = parseKeyCombo(keycombo);
    }
    executeAction(a);
    lastEventLabel = "App Trigger";
    lastEventTime  = millis();
    displayDirty   = true;
    sendOk();
  });

  // Called from the setup AP (or from STA mode, to switch networks). Attempts the join
  // synchronously — WIFI_AP_STA keeps the AP interface alive throughout. NOTE: the
  // ESP32 has a single radio, so the soft-AP has to move to the router's channel while
  // STA connects; a client on the setup AP can be dropped before this response arrives.
  // Clients must treat a lost connection as "probably joined — look for cliqmod.local".
  server.on("/api/wifi/join", HTTP_POST, []() {
    if (!requireAuth()) return;
    JsonDocument doc;
    if (!parseBody(doc)) return;

    String ssid = doc["ssid"]     | "";
    String pass = doc["password"] | "";
    if (ssid.length() == 0 || ssid.length() > 32) { sendJsonError(400, "SSID must be 1-32 characters"); return; }
    if (pass.length() > 63)                       { sendJsonError(400, "password too long (max 63)");  return; }

    // From the setup AP: keep the AP alive during the attempt. From home WiFi (STA): do
    // NOT switch to AP+STA — that brings the soft-AP up with whatever config the driver
    // last had, which on a device upgraded from older firmware was the published
    // "cliqmod1" password (or an open "ESP_xxxx" network on a fresh chip).
    bool wasAP = isAPMode;
    WiFi.mode(wasAP ? WIFI_AP_STA : WIFI_STA);
    bool ok = tryConnectSTA(ssid, pass, WIFI_CONNECT_TIMEOUT_MS);

    JsonDocument resp;
    if (ok) {
      saveWifiCreds(ssid, pass);
      isAPMode = false;
      resp["ok"] = true;
      resp["ip"] = WiFi.localIP().toString();
      // Restart shortly after so the device comes up cleanly in pure STA mode.
      restartPending  = true;
      restartAtMillis = millis() + 2000;
    } else {
      // Don't save bad credentials. From the setup AP, drop back to pure AP; from home
      // WiFi the old connection is already gone, so reboot to rejoin the saved network
      // (or fall back to the AP if that fails too).
      if (wasAP) startAPMode();
      else { restartPending = true; restartAtMillis = millis() + 1000; }
      resp["ok"]    = false;
      resp["error"] = lastWifiError;
    }
    String out; serializeJson(resp, out);
    server.send(200, "application/json", out);
  });

  server.on("/api/wifi/forget", HTTP_POST, []() {
    if (!requireAuth()) return;
    forgetWifiCreds();
    sendOk();
    restartPending  = true;
    restartAtMillis = millis() + 1000;
  });

  server.on("/api/rescan", HTTP_POST, []() {
    if (!requireAuth()) return;
    assignAddresses(ADDR_LEFT,  WireLeft,  SDA_LEFT,  SCL_LEFT,  leftModules);
    assignAddresses(ADDR_RIGHT, WireRight, SDA_RIGHT, SCL_RIGHT, rightModules);
    sendOk();
  });

  server.onNotFound([]() { sendJsonError(404, "not found"); });

  server.begin();
  Serial.printf("[WEB] Started - http://%s/  (http://%s.local/ on home WiFi)\n",
                currentIP().c_str(), MDNS_HOSTNAME);
}

// ============================================================
//  SETUP
// ============================================================

void setup() {
  // USB: with "USB CDC On Boot: Enabled" the core starts TinyUSB in app_main(), BEFORE
  // setup() runs. That still works because the HID and MIDI interfaces are registered
  // by the constructors of the global `Keyboard` / `MIDI` objects, which run even
  // earlier — so the first enumeration already has CDC + HID + MIDI. The USB.begin()
  // below is a no-op in that configuration.
  // Consequence: USB.productName()/manufacturerName() can't be set from the sketch (they
  // are ignored once the stack is up), so the host lists the device — including its MIDI
  // port — under the core's default name "ESP32S3_DEV". Renaming it needs the
  // USB_PRODUCT / USB_MANUFACTURER defines at build time (custom board entry or
  // PlatformIO build_flags).
  Serial.begin(115200);
  Keyboard.begin();
  MIDI.begin();
  USB.begin();

  // Separately: in USB-OTG mode `Serial` is a USB CDC endpoint, so anything printed
  // before enumeration completes goes nowhere. Wait (bounded, so a headless boot on a
  // charger doesn't hang) before logging, otherwise the boot banner is silently lost.
  unsigned long usbWaitStart = millis();
  while (!Serial && (millis() - usbWaitStart) < 1500) delay(10);

  // Bounds how long a Serial write can stall when no host is draining the buffer; the
  // stock 100ms is enough to hitch the main loop. Do NOT use 0 — that makes writes
  // non-blocking and silently DISCARDS anything not immediately sendable.
  Serial.setTxTimeoutMs(10);

  Serial.println("\n[CLIQMOD] v" FW_VERSION " booting");
  Serial.println("[USB] HID keyboard + MIDI + serial ready");

  // Pins
  pinMode(ENC_CLK,   INPUT_PULLUP);
  pinMode(ENC_DT,    INPUT_PULLUP);
  pinMode(ENC_SW,    INPUT_PULLUP);
  pinMode(BTN_LEFT,  INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);

  // ADDR low = every module on the chain is held in reset/unaddressed until enumeration.
  pinMode(ADDR_LEFT,  OUTPUT); digitalWrite(ADDR_LEFT,  LOW);
  pinMode(ADDR_RIGHT, OUTPUT); digitalWrite(ADDR_RIGHT, LOW);
  // The internal ~45k pull-up is only a backstop: a shared INT line across 3 modules and
  // their pogo contacts needs a real 10k pull-up to 3.3V on the brain.
  pinMode(INT_LEFT,   INPUT_PULLUP);
  pinMode(INT_RIGHT,  INPUT_PULLUP);
  attachInterrupt(INT_LEFT,  onIntLeft,  FALLING);
  attachInterrupt(INT_RIGHT, onIntRight, FALLING);

  // I2C: exactly two controllers on the ESP32-S3. Left bus (I2C0 / Wire) also carries
  // the LCD; right bus is I2C1 / Wire1.
  WireLeft.begin(SDA_LEFT,   SCL_LEFT,  I2C_FREQ);
  WireRight.begin(SDA_RIGHT, SCL_RIGHT, I2C_FREQ);
  for (int i = 0; i < 3; i++) {
    clearModule(leftModules[i]);
    clearModule(rightModules[i]);
  }
  probeLcd();

  // Storage + secrets
  loadProfiles();
  loadOrCreateSecrets();

  // WiFi + web — tries saved credentials (STA) first, falls back to setup AP
  setupNetworking();
  setupWebServer();

  // Pairing info goes to the USB serial log (physical access only) so the device is
  // usable even with no display attached.
  Serial.printf("[PAIR] API pairing code: %s\n", pairingCode.c_str());
  Serial.printf("[PAIR] Setup AP '%s' password: %s\n", AP_SSID, apPassword.c_str());
  emitDeviceInfo();
  lastDeviceInfo = millis();

  // Startup
  startupTime  = millis();
  startupDone  = false;
  displayDirty = true;

  Serial.println("[CLIQMOD] Boot complete");
}

// ============================================================
//  LOOP
// ============================================================

void loop() {
  // Startup animation
  if (!startupDone) {
    if (millis() - startupTime > 250) {
      startupTime = millis();
      startupDots++;
      displayDirty = true;
    }
    if (startupDots >= 8 || !lcdOk) {   // no point animating on a missing display
      startupDone   = true;
      lcdNeedsClear = true;
      displayDirty  = true;
    }
    updateDisplay();
    server.handleClient();
    return;
  }

  // First loop: enumerate both chains
  static bool firstLoop = true;
  if (firstLoop) {
    firstLoop = false;
    assignAddresses(ADDR_LEFT,  WireLeft,  SDA_LEFT,  SCL_LEFT,  leftModules);
    assignAddresses(ADDR_RIGHT, WireRight, SDA_RIGHT, SCL_RIGHT, rightModules);
    lastHotplugScan = millis();
  }

  // Input
  readEncoder();
  readButtons();

  // Module interrupts. INT is a shared open-drain line: whichever module(s) pulled it
  // low are found by polling every module on that chain. Bug fix: if a module still has
  // events queued it keeps INT low, and a FALLING-edge interrupt never fires again for a
  // line that never went high — re-arm the poll while the line is still asserted.
  if (intLeftFlag) {
    intLeftFlag = false;
    pollModuleData(WireLeft, leftModules);
    if (digitalRead(INT_LEFT) == LOW && countPresent(leftModules) > 0) intLeftFlag = true;
  }
  if (intRightFlag) {
    intRightFlag = false;
    pollModuleData(WireRight, rightModules);
    if (digitalRead(INT_RIGHT) == LOW && countPresent(rightModules) > 0) intRightFlag = true;
  }

  // Heartbeat (module presence check — unrelated to the serial heartbeat below)
  if (millis() - lastHeartbeat > HEARTBEAT_MS) {
    lastHeartbeat = millis();
    pingModules();
  }

  // Hot-plug: look for a newly attached module at the end of any chain that has room.
  if (millis() - lastHotplugScan > HOTPLUG_SCAN_MS) {
    lastHotplugScan = millis();
    hotplugScan(ADDR_LEFT,  WireLeft,  leftModules);
    hotplugScan(ADDR_RIGHT, WireRight, rightModules);
  }

  // Serial heartbeat — the Mac companion app's only signal that a brain is on the
  // other end of the USB serial line (see SERIAL_PROTOCOL.md)
  if (millis() - lastSerialHeartbeat > SERIAL_HEARTBEAT_MS) {
    lastSerialHeartbeat = millis();
    emitSerialHeartbeat();
  }
  if (millis() - lastDeviceInfo > DEVICE_INFO_MS) {
    lastDeviceInfo = millis();
    emitDeviceInfo();
  }

  // Debounced persist of an encoder-driven profile change
  if (activeSavePending && (long)(millis() - activeSaveAt) >= 0) {
    saveActiveProfileIndex();
    activeSavePending = false;
  }

  // Clear event label after timeout
  if (lastEventLabel.length() > 0 &&
      (millis() - lastEventTime) > EVENT_DISPLAY_MS) {
    lastEventLabel = "";
    displayDirty   = true;
  }

  // Web
  server.handleClient();

  // Deferred restart (after a successful /api/wifi/join or /api/wifi/forget) — done here
  // rather than inside the handler so the HTTP response has time to actually leave the
  // TCP socket before the device reboots.
  if (restartPending && (long)(millis() - restartAtMillis) >= 0) {
    if (activeSavePending) saveActiveProfileIndex();
    Serial.println("[SYSTEM] Restarting...");
    delay(50);
    ESP.restart();
  }

  // Display
  updateScreenSaver();
  updateDisplay();
}
