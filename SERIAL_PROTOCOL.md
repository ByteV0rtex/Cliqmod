# Cliqmod Brain ↔ Mac Companion Serial Protocol (v1)

Carried over the same native USB port already used for HID keyboard output. With the
board set to `USB Mode: USB-OTG (TinyUSB)` and `USB CDC On Boot: Enabled`, that port is a
composite USB device — CDC serial + HID keyboard + USB-MIDI — so no extra cable or
connection is needed. (The DevKit's *other* USB-C port goes to a USB-UART bridge and does
not carry this protocol.)

## Framing

Every protocol message is exactly one line: a fixed prefix, a compact JSON object, and a
newline.

```
CLIQ1|{"type":"...", ...}\n
```

The brain's existing human-readable debug logs (`[WIFI] ...`, `[MACRO] Fired: ...`, etc.)
are unaffected and keep printing on the same stream — they just don't start with
`CLIQ1|`, so the Mac app's line reader filters on that prefix and ignores everything else
as plain debug text.

Baud rate: irrelevant. This is a native USB CDC port, so data moves at USB speed whatever
baud rate the host sets (`Serial.begin(115200)` is just the Arduino convention). The one
exception: opening the port at **1200 baud** and dropping DTR reboots the brain into its
USB bootloader (that's how "Upload Mode: USB-OTG CDC" flashes it), so a host app must
never use 1200.

## Messages (brain → Mac)

### `heartbeat`

Sent every ~2 seconds. This is the Mac app's *only* signal that a brain is actually on
the other end of the serial line — there's no clean USB CDC "connected" event to hook on
the firmware side with plain Arduino `Serial`, so "have I seen a heartbeat in the last
few seconds" stands in for a connection state.

```json
{"type":"heartbeat","firmware":"0.5.0","activeProfile":0,"profileName":"Default"}
```

### `device_info` (firmware 0.5.0+)

Sent once at boot and then every ~10 seconds.

```json
{"type":"device_info","firmware":"0.5.0","mode":"sta","ip":"192.168.1.42",
 "hostname":"cliqmod.local","apSsid":"Cliqmod","apPassword":"7KQ2MXH4PT","pairingCode":"9RT4WB"}
```

- `pairingCode` must be sent as the `X-Cliqmod-Token` header on every `/api/...` request
  (web UI, phone app). Without it the brain answers `401`.
- `apPassword` is the WPA2 password of the brain's setup access point. It's random per
  device, generated on first boot. The old shared `cliqmod1` password is gone.
- `mode` is `"ap"` (setup access point at `ip` = 192.168.4.1) or `"sta"` (joined a home
  network; reachable at `hostname`).

These are secrets. They're sent here because only someone with physical access to the
USB cable can read them. The same information is on the brain's display (Menu > WiFi).
The Mac companion app shows them under **Pairing** in its menu.

### `companion_action`

Sent whenever a mapping whose action type is `ACTION_COMPANION` fires — either from a
physical module event, or from the brain executing a stored mapping via `/api/trigger`.

```json
{"type":"companion_action","requestId":123,"subtype":"openApp","payload":"Spotify"}
```

`subtype` is one of:
- `openApp` — `payload` is the app's display name, e.g. `"Spotify"`
- `runShortcut` — `payload` is the Shortcut's name, e.g. `"Focus Mode"`
- `runAppleScript` — `payload` is literal AppleScript source, e.g.
  `"tell application \"Finder\" to activate"`

The Mac app only runs `runAppleScript` if the user has switched on **Allow AppleScript
actions** in its menu (off by default). An AppleScript can `do shell script`, so this is
arbitrary code execution on the Mac. It also refuses app and Shortcut names that start
with `-` or contain control characters.

`requestId` is a monotonically increasing counter the brain assigns per companion
action fired. Not used for anything in v1 (fire-and-forget) — reserved so a future
`result` message from the Mac (see below) can reference which request it's reporting on.

## Messages (Mac → brain) — not implemented in v1

Deliberately deferred rather than half-built: a `result` message
(`{"type":"result","requestId":123,"ok":true}`) would let the brain show "Opened
Spotify" on its LCD the way `lastEventLabel` already works for HID actions. Skipped for
now to keep the first version fire-and-forget and testable without needing the Mac side
built first.

## Why reuse `modifier`/`str` on the existing `HIDAction` struct instead of new fields

When `type == ACTION_COMPANION`:
- `modifier` holds the subtype as a plain integer (`0 = openApp`, `1 = runShortcut`,
  `2 = runAppleScript`) — this byte is otherwise CTRL/SHIFT/ALT/GUI bitflags, meaningless
  for a companion action, so it's free to repurpose.
- `str` holds the payload text (app name / shortcut name / script source).
- `keycode` is unused (0).

This avoids growing the `Mapping`/`HIDAction` struct at all, which matters because its
size multiplies by `MAX_PROFILES × MAX_MAPPINGS` (8 × 48) in flash and in the JSON API
responses.

`HIDAction.str` was bumped from 20 to 64 characters to comfortably fit app/shortcut
names and short one-line AppleScript commands — full multi-line scripts still won't fit
and aren't a v1 goal.

### Where profiles are stored (and why not NVS)

Profiles are stored as raw struct bytes. `sizeof(Profile)` is 4,388 bytes, so the five
default profiles are about 21.9 KB. That is more than the whole 20 KB NVS partition, which
the WiFi driver and PHY calibration also use. Under firmware ≤ 0.4.x, `putBytes()` failed
silently: profile and mapping changes were never actually written and were lost on every
reboot. A dump of a real board's NVS contained no profile data at all.

Since 0.5.0 profiles live in a single file, `/profiles.bin`, on **LittleFS** in the
flash's `spiffs` data partition. That's why the board needs a partition scheme that
includes one. The file is written to a temp file and renamed, so a power cut mid-save
keeps the previous copy.

The file starts with a header: magic `CLQP`, `PROFILE_SCHEMA_VERSION`, `sizeof(Profile)`
and the profile count. Loading validates all of them and falls back to defaults on any
mismatch. **Bump `PROFILE_SCHEMA_VERSION` whenever the `Profile`, `Mapping`, or
`HIDAction` layout changes.** That's what turns a layout change into a clean reset
rather than silent corruption.

NVS still holds the small things:
- the active-profile index (`cliqmod/active`)
- the obfuscated home-WiFi credentials (`wifi_cfg`)
- the AP password and pairing code (`security`)

The WiFi driver's own plaintext credential store is disabled (`WiFi.persistent(false)`).
On first boot after an upgrade, the brain scrubs the plaintext copies older firmware left
there.
