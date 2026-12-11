# Cliqmod ⌨️

> A fully modular, magnetically connected macro pad system built from CNC-machined aluminum.

Cliqmod is built around the idea that your tools should adapt to you — not the other way around. Snap on the modules you need, leave off the ones you don’t, and reconfigure everything from a browser (or the companion app) without touching a line of code. No cables between modules. No adapters. No reflashing.

Every module is a self-contained device with its own co-processor, power regulation, and RGB accent lighting. The brain discovers what’s attached, assigns I²C addresses automatically based on position, and keeps watching for modules being added or removed.

> [!NOTE]
> Cliqmod is currently in the prototyping stage. Hardware specs, pinouts, and firmware interfaces may change before the first full build. Only the brain firmware exists so far — module co-processor firmware and PCBs are still to come (see [Build status](#build-status)).

-----

## What makes it different

Most macro pads are a fixed grid of keys. You buy what exists and live with it. Cliqmod treats the macro pad as a platform — a brain with expansion slots. The brain handles USB output (keyboard shortcuts and MIDI), WiFi configuration, and module discovery. The modules handle their own inputs locally and only signal the brain when something actually happens.

The result is a system that scales. Add a knob and slider module on the left for your DAW. Add a button matrix on the right for your stream deck shortcuts. Dock your iPhone in front and let it act as another surface entirely. Rearrange them. Swap them out mid-session. The brain figures out what’s there.

-----

## Modules

Every module in the Cliqmod ecosystem shares the same physical and electrical interface:

- a 7-contact connector on each side: spring-loaded P75 pogo pins on the **right** face, flat gold target pads on the **left** face (see [Module connector](#module-connector-7-pin-pogo))
- neodymium magnets for alignment and hold
- an **RP2040-Zero** co-processor board (Waveshare: RP2040, USB-C, 2 MB flash, 23.5 × 18 mm), which also makes the module’s 3.3 V
- WS2812B RGB LEDs running along the bottom edge of the enclosure behind a frosted acrylic diffuser

The RGB strip wraps around the front corners so every exposed face glows. Connected sides are flush and hidden — only the outer edges light up. Each module controls its own LEDs independently.

Parts lists for the Knob + Slider and Button Matrix, for the breadboard prototype and the finished module: [`Hardware/module-parts.md`](Hardware/module-parts.md).

> **Why the RP2040-Zero?** A module needs SDA, SCL, INT, two ADDR lines and an LED output before it reads a single control, and a Knob+Slider adds six encoder pins and two fader ADC channels. The RP2040-Zero has:
>
> - 20 GPIO on its edge, hardware I²C, 4 ADC inputs, and PIO to drive the LEDs
> - easy buying: hobby shops stock it widely
> - programming over its own USB-C, with no extra programmer
> - the same Arduino core as the [Pico 2 module simulator](Firmware/Pico/README.md), so the module firmware ([`Firmware/Fader`](Firmware/Fader/README.md), [`Firmware/Buttons`](Firmware/Buttons/README.md)) grew out of that code
> - edge pads that solder flat onto a carrier board, so the first module PCBs need no fine-pitch chip soldering
>
> An earlier plan used the CH32V003F4P6. It’s far cheaper and draws less power, but it’s hard to buy locally and needs a WCH-LinkE programmer. A bare RP2040 (or that chip) can come back once the design is proven.

-----

### Brain

> The core of the system. Required.

**Enclosure:** ~90×90×35mm CNC-machined aluminum, square footprint, with an RF window (see [Physical design](#physical-design))  
**MCU:** ESP32-S3 DevKitC-1 (240MHz dual-core, native USB, WiFi). The DevKitC-1U variant with an external antenna is preferred inside metal.  
**Display:** 1.3” SH1106 OLED (128×64) over SPI. The prototype runs either that OLED or a 1602A character LCD over I²C: set `DISPLAY_KIND` at the top of the firmware. The OLED dims after a minute without input and switches off after ten, so it doesn’t burn in. On a dark screen the encoder’s first turn or press only wakes it; the buttons and module controls always act.  
**Controls:** 1× EC11 rotary encoder with click, 2× MX key switches with keycaps (the same switches and caps as the Button Matrix)  
**Connectivity:** USB-C (native USB to the host computer: HID keyboard + USB-MIDI + serial), module connectors left and right  
**Back panel:** USB-C port, WS2812B status LED

The brain runs two independent I²C buses — one for the left module chain, one for the right. These are the ESP32-S3’s only two I²C controllers, which is why the production display uses SPI. Two buses give each side a fresh 400pF capacitance budget and mean a fault on one side can’t bring down the other. A hot-swap I²C buffer (TCA4311A or PCA9511A) sits at each connector port. It pre-charges the bus and only connects once the bus is idle, so a module snapping on mid-transfer doesn’t corrupt traffic to the others.

On boot the brain enumerates both chains over the ADDR line, loads the last-used profile from flash, and brings up networking (see [Connectivity](#connectivity) below). With a saved home network this takes a few seconds. If that network is unreachable, the brain waits up to 15 s before falling back to its setup access point.

**Brain controls on the home screen:**
- turning the encoder switches the active profile
- a short click opens the menu
- holding the encoder fires the **Brain Enc Hold** mapping
- the two buttons fire their own mappings (**Brain Btn Left** / **Brain Btn Right**)

Inside the menus, the left button jumps home and the right button steps forward. Encoder rotation itself is not mappable, because it drives the profile switcher and the menu.

-----

### Knob + Slider

> Analog control for DAWs, color grading, and anything that benefits from physical faders.

**Enclosure:** ~90×130×35mm (W×D×H) CNC-machined aluminum. It lies flat like the other modules, with its controls on top: two channel strips side by side, each an encoder behind a fader. It's 40 mm deeper than the rest. The back edges line up, so the USB cables leave in one line, and the faders reach toward you.  
**Controls:** 2× EC11 rotary encoders with click, 2× 60 mm-travel B10K linear slide potentiometers (≈75 mm body, e.g. Bourns PTA6043). A “75 mm” *travel* fader has an ~88 mm body and would push the case well past 130 mm deep.  
**Fader feedback:** a WS2812B strip beside each fader, glowing through the top, that shows the fader’s position

Encoders and faders work differently, because they are different kinds of control:

- **Encoders** are relative, so they map to keyboard shortcuts. Each encoder has five separately mappable events: turn CW, turn CCW, click, hold+turn CW, and hold+turn CCW. So “hold and turn” can do something completely different from a plain turn.
- **Faders** are absolute, and a keyboard can’t say “set volume to 63%”. So faders don’t map to keystrokes at all: each one sends its own **USB-MIDI Control Change** on channel 1. The left chain uses CC 20–31 and the right chain CC 102–113, four per position (the brain’s web UI and the app show each fader’s CC number). Every DAW, DaVinci Resolve, and OBS (via a MIDI plugin) can bind those.

Pickup / soft takeover, where a parameter doesn’t jump to the fader’s physical position until the fader passes the current value, is handled **on the host**. Only the host knows the parameter’s current value. Most DAWs and Resolve have a “pickup” or “soft takeover” option for MIDI controllers.

The LED strip shows the fader’s own position. A real audio level meter would need the host to send levels back (e.g. over MIDI), which isn’t implemented.

**Example uses**

- Volume / pan per channel in a DAW
- Lift / gamma / gain in DaVinci Resolve color grading
- Layer opacity / brush size / flow in Photoshop (via a MIDI-to-shortcut tool)
- OBS source volumes
- Game audio mixing (master / music / SFX)

-----

### Button Matrix

> A 4×4 mechanical macro pad with hot-swap switches and full NKRO.

**Enclosure:** ~90×90×25mm CNC-machined aluminum (same footprint as the brain, shallower profile; keycaps stand above it)  
**Switches:** 4×4 hot-swap MX sockets — compatible with any Cherry MX-style switch  
**Recommended switches:** Gateron Yellow (linear, smooth) or Gateron Red (linear, light)  
**Matrix scanning:** a 4×4 matrix with one diode per switch, scanned directly by the co-processor (8 GPIO). The diodes are what give true N-key rollover. No shift register is needed. If you would rather wire every switch to its own input with two 74HC165s instead, drop the diodes, because a direct-wired layout needs none.

Keycaps are standard MX spacing (19.05mm), so any MX keycap set works: 4 × 19.05 = 76.2 mm fits the 90 mm face with ~7 mm per side for walls. The hot-swap sockets mean you can change switches without soldering.

Every key is independently mappable per profile, and switching profiles re-maps all 16 keys at once. There are no layers within a profile.

**Example uses**

- Application shortcut grid (cut, copy, paste, undo, redo, save…)
- Stream deck replacement (scene switching, mic mute, clip creation)
- Gaming macro panel
- Numpad

-----

### iPhone Dock

> A stand that turns your iPhone into another Cliqmod surface. Comes in two variants — with or without wireless charging.

**Enclosure:** ~90×90×100mm CNC-machined aluminum base + angled stand (matches the brain/matrix footprint, sits at phone-viewing angle)  
**Phone presence:**
- **charging variant:** the Qi transmitter IC already detects a receiver on the pad
- **no-charging variant:** an IR proximity sensor (e.g. VCNL4040) or a hall sensor, which works with MagSafe iPhones

A plain NTAG213/215 can’t do presence detection. It’s passive, and the co-processor has no way to know a phone just read it.  
**Window insert:** acrylic or nylon cutout behind the coil/NFC tag — CNC aluminum blocks NFC reads and induces eddy-current losses in a Qi coil, so this section can't be solid metal like the rest of the enclosure

**No-charging variant** — fully cable-free. The NFC tag is passive (powered by the phone's own NFC field), and the presence sensor and co-processor draw a few mA from the shared pogo VCC bus like every other module. Nothing exits the enclosure at all.

**Charging variant** — the Qi coil needs far more current than the pogo bus can supply, so it gets its own USB-C input. That cable exits low on the **back** edge through a small machined channel, the same way the brain's USB-C port sits on its back panel. It lies flat against the desk and isn't visible from the front or sides, but from behind it is still a cable. Charging current never touches the shared pogo bus.

Keep the NFC tag **outside** the Qi coil’s area. A transmitter’s foreign-object detection sees an NFC antenna as a foreign object and refuses to charge, and the field can damage the tag.

Both variants use the standard 7-pin connector for I²C status reporting — "phone placed" / "phone removed" is a normal event to the brain, the same way a button press is.

Placing an awake iPhone on the dock lets it read the NFC tag. iOS then shows a notification, and tapping it opens the Cliqmod app on the chosen profile. To skip the tap, set up a Shortcuts **NFC personal automation** with “Run Immediately”. Either way the phone has to be awake, and iOS doesn’t read tags while the camera, Apple Pay or a Core NFC session is in use. iOS doesn’t allow a tag to launch an app silently from a locked phone. The app then renders that profile as a virtual deck (see [Companion App](#companion-app)) or hands control to Config mode.

**Example uses**

- Drop your phone on the desk and jump into Deck mode with one tap (or none, via a Shortcuts automation)
- Use the phone as a temporary extra 8-button surface without adding hardware modules
- Charge while it doubles as a secondary macro screen (charging variant)

-----

## Companion App

There are two companion apps.

**iPhone app (SwiftUI)** — talks to the brain over WiFi, with two modes:

- **Deck mode** renders the current profile as a virtual grid of buttons on the phone. It’s a second surface for the same profile data, not a separate app with its own state.
- **Config mode** is the mobile equivalent of the brain’s web UI: assign mappings, switch profiles, check connected modules, rescan the chain. The web UI stays available as a zero-install fallback.

On first connect the app asks for the brain’s **pairing code** (see [Security](#security)).

**Mac menu-bar app** — talks to the brain over the same USB cable that carries the keyboard. It lets a mapping do things a keyboard can’t: **open an app**, **run a Shortcut**, or **run an AppleScript**. AppleScript is off until you switch it on in the menu. The menu also shows the brain’s pairing code and setup-WiFi password. The serial protocol is documented in [SERIAL_PROTOCOL.md](SERIAL_PROTOCOL.md).

-----

## How it works

### Architecture

Each module runs its own co-processor. When a control changes — a key press, an encoder turn, a fader move, a phone placed on the dock — the co-processor queues the event and pulls the chain’s **INT** line low.

INT is a single **shared, open-drain** line per chain. Every module on that side is wired to the same pin, because the connector has one INT contact, so there’s no way to give each module its own line. When INT goes low, the brain reads the event register of each module on that chain. That’s at most three short I²C reads, well under a millisecond at 100 kHz. A module keeps INT low while it still has events queued, and the brain keeps reading until INT is released, so bursts aren’t lost.

Each module drives its own LEDs. Colour and brightness commands reach it over I²C.

### Connectivity

The brain tries to join a saved home WiFi network (STA mode) at boot. If no credentials are saved, or the join fails, it automatically falls back to broadcasting its own access point. So the device always works, even on an unfamiliar network. The setup AP is WPA2-protected with a **per-device random password**, shown on the brain’s display and in the Mac app.

The phone app finds the brain at `192.168.4.1` (setup AP) or `cliqmod.local` (mDNS, on your home network). mDNS can be unreliable across some routers. A QR code on the OLED carrying the IP and pairing code is **planned** for that case but not built yet.

### I²C addressing

Position on the chain determines the address:

|Chain        |Position 1|Position 2|Position 3|
|-------------|----------|----------|----------|
|Left (I²C 0) |`0x10`    |`0x11`    |`0x12`    |
|Right (I²C 1)|`0x20`    |`0x21`    |`0x22`    |

A module can’t learn its position by counting pulses on a shared ADDR wire: every module on the wire would see the same pulses and pick the same address. Instead, **ADDR is daisy-chained**. Each module has an ADDR contact on both faces and only passes ADDR on to the next module after it has been addressed itself:

1. The brain holds ADDR **low** for ≥ 5 ms. Every module forgets its address and holds its own downstream ADDR low, so the reset ripples down the chain.
2. The brain drives ADDR **high**. Only the first module is now enabled. An enabled module that has no address answers at the default address **`0x08`**.
3. The brain writes `[0xA0, address]` to `0x08`. The module takes that address and drives its downstream ADDR high, enabling the next module, which now answers at `0x08`.
4. Repeat until nothing answers at `0x08`.

A module tells which face is upstream by which ADDR contact goes high first. That’s what lets the same module work on either side of the brain.

**Hot-plug:**
- A module snapped onto the end of a chain powers up unaddressed and is enabled by its neighbour. The brain probes `0x08` every 3 s and adds it.
- When a module disappears, the brain re-enumerates that whole side, because everything past it lost power too.

No solder jumpers. No DIP switches. Plug in anywhere.

### Module bus protocol (registers)

|Register / command|Direction|Contents|
|---|---|---|
|`0x00` EVENT|read 4 bytes|`type`, `controlId`, `delta` (signed), `value`. `type` 0 = no event.|
|`0x01` TYPE|read 1 byte|`0x01` Knob+Slider, `0x02` Button Matrix|
|`0x02` LABEL|read ≤15 bytes|printable ASCII name|
|`0xA0` SET_ADDR|write 1 byte|new 7-bit address (only accepted while at `0x08`)|

Event types:

|`type`|Event|
|---|---|
|`0x01`|encoder turn (`delta` = steps)|
|`0x02`|encoder click|
|`0x03`|encoder hold+turn|
|`0x04`|fader (`value` 0–255)|
|`0x05`|button|

### Fault tolerance

- **Heartbeat:** the brain pings every known module every 500ms. A missing module is dropped from the display and the API at once, and that chain is re-enumerated.
- **Hot-plug:** new modules are picked up within ~3 s (see above).
- **Bus lockup recovery:** if SDA is stuck low, the brain releases the bus and clocks SCL up to 9 times until the stuck module lets go. It then sends a STOP and re-initialises the bus. This all runs automatically. The lines are only ever pulled low or released, never driven high, so recovery can’t short a module that is holding a line.
- **Bus isolation:** a hot-swap I²C buffer on each connector port (see [Brain](#brain)).

-----

## Module connector (7-pin pogo)

2.54mm pitch, ~18mm wide. Gold-plated P75 spring pins sit on the **right** face of every module (and of the brain), with flat gold pads on the **left** face. Two pin faces can’t mate, and this one rule works for both chains: on the left chain each module’s pins meet the pads of the unit to its right, and on the right chain each module’s pads meet the pins of the unit to its left. Pin order is defined front-to-back, so mating faces line up. Seen head-on, one face is the mirror image of the other.

|Pin|Signal|Notes|
|---|------|-----|
|1  |VCC 5V|Each module makes its own 3.3 V from it (the RP2040-Zero’s on-board regulator; see **Regulator** below)|
|2  |GND   |Use a longer pogo pin for GND so ground makes contact first when a module snaps on|
|3  |SDA   |Passes straight through. Pull-ups are in the brain only (both sides of its port buffer).|
|4  |SCL   |Same as SDA|
|5  |INT   |Shared, open-drain, active-low, passes straight through. 10 kΩ pull-up in the brain.|
|6  |RGB   |Reserved. Each module drives its own LEDs locally. Using this contact as a second VCC halves the supply resistance.|
|7  |ADDR  |Daisy-chained, **not** passed through (see [I²C addressing](#i2c-addressing))|

**Regulator.** An AMS1117 needs ~1.1–1.3 V of headroom. USB VBUS can legally sag to 4.75 V at the host, and a few pogo hops lose a bit more, which leaves an AMS1117 at the edge of regulation. Use an LDO with ≤ 300 mV dropout instead (AP2112K-3.3, XC6220 or similar). The RP2040-Zero brings its own regulator. Check its dropout against this before the first module PCB; the schematic is on Waveshare’s wiki.

**LED data level.** A WS2812B powered from 5 V needs ≥ 0.7 × VDD = 3.5 V on its data input, and a 3.3 V co-processor can’t provide that. Put a 74AHCT1G125 (5 V-powered, TTL input) between the co-processor and the first LED.

**Power budget.** Everything — brain, WiFi, every module and every LED — shares one USB port:

- USB 2.0 guarantees **500 mA**.
- A USB-C host may advertise 1.5 A or 3 A, but the brain needs a CC-sensing chip to know it’s allowed to draw that.
- One WS2812B at full white draws ~60 mA, so twenty of them is 1.2 A.
- Each module’s RP2040 draws roughly 10–25 mA, depending on its clock speed. Six modules can take ~150 mA before a single LED is lit. Run them at a lower clock to save power.

“Full brightness on several modules” isn’t possible on USB power. The firmware must enforce a **global LED current limit** that leaves room for the brain and the modules’ own draw (on a 500 mA port, the LEDs get ~250 mA at most, less with a full chain). Pogo-pin resistance (tens of mΩ per contact) is a minor effect by comparison. The iPhone Dock’s charging variant has its own USB-C supply and doesn’t count.

-----

## Configuration

### Web interface

When it isn’t joined to a home network, Cliqmod broadcasts a WiFi access point called **Cliqmod**. Its password is unique to each brain and is shown on the display (Menu > WiFi) and in the Mac app. Join it and open `192.168.4.1` in any browser. On your home network, use `http://cliqmod.local`. No app, no drivers, no install.

The page asks once for the brain’s 6-character **pairing code** (on the display, last WiFi page, or in the Mac app). From the web UI you can:

- Switch between profiles instantly
- Add, edit, and remove control mappings
- Assign a key combo, a typed string, or a Mac companion action (open app / run Shortcut / AppleScript) to any control
- See which modules are currently connected
- Trigger a module rescan
- Join or forget a WiFi network

**Key combo format.** Modifiers and keys are joined with `+`, e.g. `CTRL+Z`, `CMD+SHIFT+4`, `SHIFT+ALT+F4`, `F13`.
- Modifiers: `CTRL`/`CONTROL`, `SHIFT`, `ALT`/`OPT`/`OPTION`, `CMD`/`COMMAND`/`GUI`/`WIN`/`META`
- Keys:
  - any single character
  - `F1`–`F24`
  - `ENTER`/`RETURN`, `ESC`/`ESCAPE`, `TAB`, `SPACE`, `PLUS`
  - `DELETE`/`DEL`, `BKSP`/`BACKSPACE`, `INSERT`
  - `UP`, `DOWN`, `LEFT`, `RIGHT`
  - `HOME`, `END`, `PGUP`/`PAGEUP`, `PGDN`/`PAGEDOWN`
  - `CAPSLOCK`, `PRTSC`/`PRINTSCREEN`
- A modifier on its own (e.g. `GUI`) taps just that key.

**Typed strings** are sent as US-layout keystrokes. Characters with no key on a US keyboard (ü, ç, ş, ğ, …) can’t be typed over USB HID, and some punctuation comes out differently if the computer uses another layout.

### Companion app

Same capabilities as the web UI (Config mode), plus Deck mode for using an iPhone as a virtual surface. See [Companion App](#companion-app) above for how it connects.

### On-device menu

Navigate with the encoder on the brain. Click to enter, hold to go back to the home screen. The right button steps forward and the left button returns home.

```
Home screen   (turn = switch profile, click = menu, hold = "Brain Enc Hold" mapping)
  └── Menu
        ├── Profiles    — select active profile
        ├── Mappings    — browse mappings in current profile (click for details)
        ├── Modules     — L1–L3 / R1–R3: type, address, label
        ├── WiFi        — network / setup-AP password, address, pairing code
        └── About       — firmware version
```

The brain also works with no display attached. The pairing code and AP password are then printed on the USB serial log at boot and shown in the Mac app.

### Profiles

Five profiles ship by default: Default, DAW, Video Edit, Gaming and Custom. The firmware has room for 8, but there is no UI to add more yet. Each profile is a complete set of up to 48 mappings, so every control can be remapped per profile. Switching profiles takes effect immediately.

Profiles are stored in flash (LittleFS) and survive a reboot. The last active profile is restored on power-up.

-----

## Security

The brain types on your computer and can ask the Mac app to run things, so its API is protected:

- **Pairing code.** Every `/api/...` request must carry the 6-character code in an `X-Cliqmod-Token` header. That stops other devices on your WiFi from driving it. It also blocks web pages that try to reach it via cross-site requests or DNS rebinding: a custom header can’t be sent cross-origin without a CORS preflight, and the brain never approves one. Ten wrong codes in a minute lock the API for 30 s.
- **Per-device setup password.** The old shared `cliqmod1` password was published in this README. Anyone in range could join the setup AP and type on the connected computer.
- **AppleScript is opt-in** in the Mac app, and app and Shortcut names are validated.
- **WiFi credentials** are stored XOR-obfuscated in NVS. This keeps them from being readable at a glance in a flash dump, but it is *not* encryption. Real protection needs ESP32 flash encryption, which is a one-way eFuse operation. The WiFi driver’s own plaintext copy is disabled, and the plaintext copies left by older firmware are scrubbed on first boot after upgrading.

-----

## Physical design

All enclosures are CNC-machined aluminum. The RGB strip runs along the bottom edge of each module, wraps around the front face corners, and diffuses through a frosted acrylic insert. Connected sides are flush — only exposed faces glow.

**RF window.** A closed aluminum box is a Faraday cage, so the brain’s WiFi won’t get out through solid metal. Either put the DevKit’s PCB antenna directly behind a non-metal section (the acrylic diffuser or a back-panel window, with no metal over the antenna’s keep-out area), or use the **ESP32-S3-DevKitC-1U** with an external antenna on the back panel.

**Alignment.** All modules sit flat on the desk and align flush at the bottom and the back edge, where the USB cables leave. The connector and magnets sit 45 mm from the back edge on every module. The Knob+Slider is 40 mm deeper than the others and steps forward toward you, like a small mixing desk. The iPhone Dock base is 100 mm tall, and with a phone standing in it the dock is the tallest element.

**Magnets.** Magnets must out-pull the pogo springs:
- A P75 pin pushes back with roughly 0.5–1 N at working stroke, so the 7 pins push the faces apart with ~4–7 N.
- A pair of 6×2 mm N52 discs pulls ~8 N at contact, but much less across a 0.5–1 mm gap.

Use at least 4 magnet pairs per face (or larger 10×3 mm discs), keep the gap minimal, and keep magnets ≥ 5 mm from PCB components.

**Enclosure sizes:**

|Module       |Dimensions (W×D×H)|
|-------------|------------------|
|Brain        |~90 × 90 × 35mm   |
|Knob+Slider  |~90 × 130 × 35mm  |
|Button Matrix|~90 × 90 × 25mm   |
|iPhone Dock  |~90 × 90 × 100mm  |

**Printed prototype cases.** Before the aluminum versions there are 3D-printable cases.
The prototype goes through three stages: breadboard, then hand-soldered perfboard, then PCB.

- **Brain, breadboard stage:** the DevKit on a half-size breadboard, an EC11 encoder and
  two buttons. No module connectors yet.
- **Brain, perfboard stage:** the DevKit plugged into female headers on a 6 × 8 cm
  perfboard, with the magnetic module connector and four magnets in each side wall.
- **Knob + Slider and Button Matrix, perfboard stage:** an RP2040-Zero on a 4 × 6 cm
  perfboard, with the same side joint, so all three snap together. The Knob + Slider is
  90 × 130 × 35 mm. The Button Matrix is 90 × 90 × 30 mm: hand wiring needs 5 mm more
  than the PCB version.

Each brain case comes in two display versions:
- **LCD:** with the 1602 LCD, 42 mm tall (44.5 mm on perfboard). It's taller than the final
  brain because the LCD and its backpack hang about 20 mm under the top.
- **OLED:** with a 1.3" SH1106 SPI OLED, 35 mm tall, the final brain's height. Build the
  firmware with `DISPLAY_KIND` set to `DISPLAY_SH1106_SPI`.

The models, ready-to-print files, a fit-test coupon and assembly notes are in
[`Hardware/cad`](Hardware/cad/README.md). Perfboard wiring diagrams for all three are in
[`Hardware/wiring`](Hardware/wiring/).

-----

## Prototype wiring (brain)

The full pin list is at the top of `Firmware/Brain/Brain.ino`. Notes:

- **Left module bus:** SDA GPIO 10, SCL GPIO 11. The 1602A LCD shares this bus.
- **OLED (SPI):** D0/SCK GPIO 39, D1/MOSI GPIO 40, CS GPIO 41, DC GPIO 42, RES GPIO 2, VCC 3.3 V. It stays off both I²C buses.
- **Right module bus:** SDA GPIO 12, SCL GPIO 13.
- **INT:** GPIO 16 (left), GPIO 17 (right).
- **ADDR:** GPIO 18 (left), GPIO 21 (right).
- **Controls:** encoder on GPIO 4/5/6, buttons on GPIO 7 and 15.
- **Avoid GPIO 35–37.** On the common N8R8 / N16R8 boards they’re wired to the octal PSRAM and are unusable. GPIO 38 drives the DevKit’s RGB LED.
- **LCD backpack pull-ups.** A 5 V I²C LCD backpack pulls SDA/SCL up to 5 V, and ESP32-S3 pins aren’t 5 V tolerant. Use a level shifter or remove the backpack’s pull-ups.
- **Arduino board settings:**
  - Board: ESP32S3 Dev Module
  - USB Mode: USB-OTG (TinyUSB)
  - USB CDC On Boot: Enabled
  - Upload Mode: USB-OTG CDC
  - Partition Scheme: any scheme that includes a SPIFFS/LittleFS data partition (e.g. Default 4MB with spiffs)
- **USB device name.** The computer lists the brain (and its MIDI port) as “ESP32S3_DEV”. Renaming it needs the `USB_PRODUCT` define at build time.

### Testing without modules

A Raspberry Pi Pico 2 can stand in for one or two modules on a brain port. It covers addressing, events, INT and hot-plug. The sketch, wiring diagram and a step-by-step test plan are in [`Firmware/Pico`](Firmware/Pico/README.md).

-----

## Build status

- [x] System architecture
- [x] Pogo pin connector spec
- [x] I²C addressing scheme (daisy-chained ADDR — brain side implemented)
- [x] Fault tolerance design (heartbeat, recovery, hot-plug)
- [x] Brain prototype (ESP32-S3 + 1602A LCD test build)
- [x] 1.3” SH1106 SPI OLED support (same 16×2 screens as the LCD; not yet tried on hardware)
- [x] 3D-printable brain prototype case + fit-test coupon (coupon printed and its results applied; case print next)
- [x] Web configuration interface (prototype)
- [x] HID key mapping with combo parser
- [x] Profile system with flash storage (LittleFS)
- [x] USB-MIDI output for faders (brain side)
- [x] STA/AP auto-fallback WiFi
- [x] Pairing code + per-device setup password
- [x] Companion app — Deck mode + Config mode
- [x] Mac companion menu-bar app (open app / Shortcut / AppleScript)
- [x] Pico 2 module simulator for testing the brain (has run on hardware with the brain)
- [x] Bring-up test sketch for a newly soldered brain (compiles; not yet run on hardware)
- [x] Module firmware for the Knob+Slider and Button Matrix (RP2040-Zero; compiles, not yet run on hardware)
- [ ] QR-code pairing on the OLED
- [ ] Global LED current limiting
- [ ] Brain PCB layout (KiCad)
- [ ] Knob+Slider PCB layout
- [ ] Button Matrix PCB layout
- [ ] iPhone Dock design (Qi coil placement, NFC window, presence sensor, independent power input)
- [ ] CNC enclosure drawings (Fusion 360)
- [ ] Full prototype build

-----

## Tech stack

|Layer     |Technology                                     |
|----------|-----------------------------------------------|
|Brain MCU |ESP32-S3 DevKitC-1 (-1U for an external antenna), Arduino framework (ESP32 core 3.x)|
|Module MCU|RP2040-Zero (Waveshare), Arduino framework (arduino-pico core)|
|Display   |SH1106 OLED 128×64 over SPI (production + proto) / 1602A over I²C (proto)|
|RGB       |WS2812B + 74AHCT1G125 data level shifter, firmware current limit|
|ADC       |Co-processor’s built-in ADC (fader reading on Knob+Slider). An ADS1115 would add a fixed I²C address per module, and those collide when there are two on a chain.|
|Bus buffer|TCA4311A / PCA9511A hot-swap buffer per connector port|
|Key matrix|4×4 diode matrix scanned by the co-processor (Button Matrix)|
|Power reg |The RP2040-Zero’s on-board 3.3 V regulator (dropout still to be checked against the 4.75 V worst case)|
|Charging  |Qi wireless TX coil + IC (iPhone Dock, charging variant only — own back-panel USB-C supply)|
|NFC       |NTAG213/215 (iPhone Dock app launch), placed outside the Qi coil|
|USB       |ESP32-S3 native USB (no bridge chip): HID keyboard + USB-MIDI + CDC serial|
|Networking|WiFi STA with WPA2 setup-AP fallback, mDNS, pairing code (QR planned)|
|Config UI |Vanilla JS served from ESP32 over WiFi (web), SwiftUI (iPhone + Mac apps)|
|Storage   |LittleFS on the flash data partition (profiles), NVS (settings, WiFi, secrets)|

-----

## Inspirations

- [Ocreeb MK2](https://www.instructables.com/Modular-Macro-Keyboard-System-Ocreeb-MK2/) — DIY modular macro pad with magnetic I²C connectors
- [Modue](https://modue.com) — commercial modular control deck with CNC aluminum and motorized faders
- [k.no.b.less by Work Louder](https://knob.design) — magnetic numpad + knob + slider system
- [Monogram Creative Console](https://monogramcc.com) — the original inspiration for magnetic modular control surfaces

-----

*Built by ByteVortex*
