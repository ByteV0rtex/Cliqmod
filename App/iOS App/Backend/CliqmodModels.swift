//
//  CliqmodState.swift
//  Cliqmod
//
//  Created by ByteV0rtex on 18.07.2026.
//

import Foundation

// ============================================================
//  These mirror the firmware's actual JSON output 1:1 — field names,
//  types, and optionality all match buildStateJson() / buildSourcesJson()
//  in cliqmod_brain_firmware.ino. If the firmware's schema changes,
//  update here first before touching any view code.
// ============================================================

// NOTE: the project's default actor isolation is MainActor, which would make every
// synthesized Codable conformance below MainActor-isolated — and they're used from the
// CliqmodClient actor (a hard error in the Swift 6 language mode). They're plain value
// types, so they're declared `nonisolated`.

// GET /api/state
nonisolated struct CliqmodState: Codable {
    let activeProfile: Int
    let firmware: String
    // False when the brain couldn't mount its flash filesystem — changes then only last
    // until the next reboot. Optional for firmware older than 0.5.0.
    let storageOk: Bool?
    let network: NetworkStatus
    let profiles: [Profile]
    let modules: [ModuleInfo]
    let diagnostics: Diagnostics
}

nonisolated struct Diagnostics: Codable {
    let uptimeMs: Int
    let left: SideDiagnostics
    let right: SideDiagnostics
    // Optional so a brain running firmware from before these were added still decodes.
    let freeHeap: Int?
    let minFreeHeap: Int?
    let largestFreeBlock: Int?
}

nonisolated struct SideDiagnostics: Codable {
    let busRecoveries: Int       // count since boot — nonzero means the bus locked up and self-recovered
    let lastHeartbeatAgoMs: Int  // time since the last fully-clean ping of this side
    let modulesConnected: Int
    let powerBudgetMax: Int      // module-count ceiling; the real limit is USB current (README "Power budget")
}

nonisolated struct NetworkStatus: Codable {
    let mode: String        // "ap" | "sta"
    let connected: Bool
    let ssid: String
    let ip: String
    let hostname: String    // e.g. "cliqmod.local"
    let lastError: String   // empty string, not null, when there's nothing to report
}

nonisolated struct Profile: Codable {
    let name: String
    let mappings: [Mapping]
}

// Only ACTIVE mappings are ever present in this array — the firmware skips inactive
// slots entirely rather than sending 48 mostly-empty entries per profile.
nonisolated struct Mapping: Codable, Identifiable {
    let id: Int
    var label: String
    let source: String        // human-readable ("Brain Enc Hold", "Module 0x10") — display only, don't parse
    var srcCode: Int
    var controlId: Int
    var eventType: Int
    let eventTypeLabel: String  // "enc_cw", "enc_ccw", "fader", "button", "none", etc.
    var keycombo: String        // key combo string, literal text, or companion payload
    var isString: Bool
    // Optional so a brain running firmware from before companion actions still decodes.
    var isCompanion: Bool?
    var companionSubtype: String?
}

nonisolated struct ModuleInfo: Codable, Identifiable {
    let present: Bool
    let label: String
    let side: String       // "L" | "R"
    let pos: Int            // 1-3
    let address: Int        // 0 if not present
    let type: String        // "knob_slider" | "buttons" | "unknown"
    let encValues: [Int]?   // only present for knob_slider modules
    let faderValues: [Int]? // only present for knob_slider modules
    // Faders are sent to the computer as USB-MIDI CC on channel 1 (not as keystrokes),
    // one CC number per fader. Only present for knob_slider modules, firmware >= 0.5.0.
    let faderMidiCC: [Int]?

    var id: String { "\(side)\(pos)" }
}

// GET /api/sources — every mappable (source, control, event) combination available
// right now, given whatever modules are actually connected. Rebuild this list after
// every rescan or module hot-plug; it's not static.
nonisolated struct SourceEntry: Codable, Identifiable, Hashable {
    let srcCode: Int
    let controlId: Int
    let eventType: Int
    let eventTypeLabel: String
    let label: String

    var id: String { "\(srcCode)-\(controlId)-\(eventType)" }
}

nonisolated struct SourcesResponse: Codable {
    let sources: [SourceEntry]
}

// ============================================================
//  Request bodies (what the app sends)
// ============================================================

nonisolated struct SetProfileRequest: Codable {
    let index: Int
}

nonisolated struct SaveMappingsRequest: Codable {
    let profile: Int
    let mappings: [MappingPayload]
}

// `source` and `eventTypeLabel` are server-derived/display-only. POST /api/mappings
// replaces a profile's whole mapping list (there's no "edit one mapping" endpoint).
//
// `id` MUST be sent back for existing mappings: it's the mapping's slot on the brain, and
// the Deck's "fire mapping" buttons refer to mappings by it. Firmware 0.5.0 keeps every
// mapping that carries a valid id in its slot; new mappings (id nil) fill free slots.
// (Older firmware ignored it and renumbered everything on each save.)
nonisolated struct MappingPayload: Codable {
    var id: Int? = nil
    let label: String
    let keycombo: String     // doubles as the companion payload when isCompanion is true
    let srcCode: Int
    let controlId: Int
    let eventType: Int
    let isString: Bool
    var isCompanion: Bool = false
    var companionSubtype: String = ""
}

nonisolated struct WifiJoinRequest: Codable {
    let ssid: String
    let password: String
}

nonisolated struct WifiJoinResponse: Codable {
    let ok: Bool
    let ip: String?
    let error: String?
}

nonisolated struct OkResponse: Codable {
    let ok: Bool
}

/// Body of every 4xx/5xx from firmware 0.5.0+: {"ok":false,"error":"..."}.
nonisolated struct ErrorResponse: Codable {
    let ok: Bool?
    let error: String?
}

// POST /api/trigger — fires an action immediately, bypassing the brain's normal
// source-matching (which only responds to physical module interrupts). Exactly one of
// the two shapes is used per call: mappingId re-fires something already stored on the
// brain; keycombo/isString fires a one-off action that was never saved anywhere. A
// "macro" is just several of these calls in a row with delays between them — no
// sequence/macro concept exists on the firmware side at all.
nonisolated struct TriggerRequest: Codable {
    var mappingId: Int?
    var keycombo: String?
    var isString: Bool?
    var isCompanion: Bool?
    var companionSubtype: String?

    static func mapping(_ id: Int) -> TriggerRequest {
        TriggerRequest(mappingId: id, keycombo: nil, isString: nil)
    }
    static func adHoc(keycombo: String, isString: Bool = false) -> TriggerRequest {
        TriggerRequest(mappingId: nil, keycombo: keycombo, isString: isString)
    }
    /// Fires a companion action, which the brain relays to the Mac app over serial.
    /// The firmware reuses the `keycombo` field as the generic payload for these.
    static func companion(_ subtype: CompanionSubtype, payload: String) -> TriggerRequest {
        TriggerRequest(mappingId: nil, keycombo: payload, isString: nil,
                        isCompanion: true, companionSubtype: subtype.rawValue)
    }
}

// ============================================================
//  Phone-side action & layout model
// ============================================================
//  Deliberately NOT synced to the brain as a blob — the grid shape (2x4, 3x5, custom)
//  and which action lives in which slot are a phone-side rendering/config choice.
//  When an action needs to actually happen on the connected computer, it goes out via
//  CliqmodClient.trigger(...), same as any physical button press would.
// ============================================================

enum TargetOS: String, Codable, CaseIterable, Identifiable {
    case mac, windows
    var id: String { rawValue }
    var displayName: String { self == .mac ? "Mac" : "Windows" }
}

// One atomic step in a macro. `wait` exists because sequences like "Open App" need a
// pause for Spotlight/Windows Search to actually open before typing into it — there's
// no feedback loop confirming it opened, so this is inherently a fixed-delay approach,
// not a guaranteed one. Good enough for Spotlight-style search+launch; a proper
// "launch this exact app" action would need a desktop companion process with real OS
// access, which doesn't exist yet.
enum MacroStep: Identifiable, Equatable {
    case key(String)          // a key combo string, e.g. "CMD+SPACE"
    case type(String)         // literal text to type
    case wait(ms: Int)

    var id: String {
        switch self {
        case .key(let k): return "key-\(k)"
        case .type(let t): return "type-\(t)"
        case .wait(let ms): return "wait-\(ms)"
        }
    }
}

// Manual Codable rather than relying on the compiler's enum-associated-value synthesis
// (SE-0295) — that feature's exact behavior across labeled/unlabeled associated values
// isn't something worth gambling on for a file with no compiler available to check it
// against. This is a private, app-only encoding (never sent to the firmware, never read
// by anything but this same app reading back its own UserDefaults), so all that matters
// is that encode/decode round-trip consistently with each other, which an explicit
// implementation guarantees outright.
extension MacroStep: Codable {
    private enum Kind: String, Codable { case key, type, wait }
    private enum CodingKeys: String, CodingKey { case kind, value }

    init(from decoder: Decoder) throws {
        let container = try decoder.container(keyedBy: CodingKeys.self)
        let kind = try container.decode(Kind.self, forKey: .kind)
        switch kind {
        case .key:  self = .key(try container.decode(String.self, forKey: .value))
        case .type: self = .type(try container.decode(String.self, forKey: .value))
        case .wait: self = .wait(ms: try container.decode(Int.self, forKey: .value))
        }
    }

    func encode(to encoder: Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        switch self {
        case .key(let k):
            try container.encode(Kind.key, forKey: .kind)
            try container.encode(k, forKey: .value)
        case .type(let t):
            try container.encode(Kind.type, forKey: .kind)
            try container.encode(t, forKey: .value)
        case .wait(let ms):
            try container.encode(Kind.wait, forKey: .kind)
            try container.encode(ms, forKey: .value)
        }
    }
}

/// Actions the brain hands off to the Mac companion app over USB serial instead of
/// emitting as HID keystrokes. These are things the brain fundamentally cannot do on
/// its own — launching an app, running a Shortcut — because they need OS-level access.
/// Raw values match the `subtype` strings in SERIAL_PROTOCOL.md exactly.
nonisolated enum CompanionSubtype: String, Codable, CaseIterable, Identifiable {
    case openApp
    case runShortcut
    case runAppleScript

    var id: String { rawValue }

    var displayName: String {
        switch self {
        case .openApp:        return "Open App"
        case .runShortcut:    return "Run Shortcut"
        case .runAppleScript: return "Run AppleScript"
        }
    }

    var placeholder: String {
        switch self {
        case .openApp:        return "Spotify"
        case .runShortcut:    return "Focus Mode"
        case .runAppleScript: return "tell application \"Finder\" to activate"
        }
    }

    var helpText: String {
        switch self {
        case .openApp:
            return "Launches the app directly via the Mac companion app. Unlike the keystroke fallback, this doesn't depend on Spotlight timing."
        case .runShortcut:
            return "Runs a Shortcut by name. It must already exist in the Shortcuts app on the Mac."
        case .runAppleScript:
            return "Runs a one-line AppleScript. macOS will ask for Automation permission the first time."
        }
    }
}

enum ButtonAction: Equatable {
    case none
    case fireMapping(id: Int, label: String)     // re-fire something already stored on the brain
    case keyCombo(String)                         // ad-hoc, e.g. "CTRL+Z" — not stored on the brain
    case typeText(String)                          // ad-hoc literal text
    case macro([MacroStep])                        // sequence of ad-hoc steps
    case openApp(name: String, target: TargetOS)   // blind keystroke fallback — see expandedSteps()
    case companion(subtype: CompanionSubtype, payload: String)  // handed to the Mac companion app
    case switchProfile(index: Int)                  // local: calls setProfile(), no trigger involved

    static func == (lhs: ButtonAction, rhs: ButtonAction) -> Bool {
        // Manual Equatable since MacroStep's associated values make the synthesized
        // version awkward to reason about at a glance — this keeps comparisons explicit.
        switch (lhs, rhs) {
        case (.none, .none): return true
        case let (.fireMapping(a, _), .fireMapping(b, _)): return a == b
        case let (.keyCombo(a), .keyCombo(b)): return a == b
        case let (.typeText(a), .typeText(b)): return a == b
        case let (.macro(a), .macro(b)): return a == b   // was missing: every macro compared unequal
        case let (.switchProfile(a), .switchProfile(b)): return a == b
        case let (.openApp(n1, t1), .openApp(n2, t2)): return n1 == n2 && t1 == t2
        case let (.companion(s1, p1), .companion(s2, p2)): return s1 == s2 && p1 == p2
        default: return false
        }
    }

    /// Expands any action into the flat sequence of ad-hoc trigger steps needed to
    /// actually execute it. `.fireMapping`, `.switchProfile` and `.companion` are
    /// handled separately by the caller since they aren't ad-hoc HID sequences.
    func expandedSteps() -> [MacroStep] {
        switch self {
        case .keyCombo(let k): return [.key(k)]
        case .typeText(let t): return [.type(t)]
        case .macro(let steps): return steps
        case .openApp(let name, let target):
            // Blind, timed keystroke sequence — there's no confirmation the app opened,
            // or even that the search field was focused in time. Kept because it's the
            // only option on Windows, which has no companion app; on Mac prefer
            // .companion(.openApp, name), which actually launches the app directly.
            switch target {
            case .mac:
                return [.key("CMD+SPACE"), .wait(ms: 450), .type(name), .wait(ms: 250), .key("ENTER")]
            case .windows:
                return [.key("GUI"), .wait(ms: 450), .type(name), .wait(ms: 250), .key("ENTER")]
            }
        case .none, .fireMapping, .switchProfile, .companion:
            return []
        }
    }

    var summary: String {
        switch self {
        case .none: return "Unassigned"
        case .fireMapping(_, let label): return label
        case .keyCombo(let k): return k
        case .typeText(let t): return "Type: \(t)"
        case .macro: return "Macro"
        case .openApp(let name, let target): return "Open \(name) (\(target.displayName))"
        case .companion(let subtype, let payload): return "\(subtype.displayName): \(payload)"
        case .switchProfile(let i): return "Profile \(i + 1)"
        }
    }
}

extension ButtonAction: Codable {
    private enum Kind: String, Codable {
        case none, fireMapping, keyCombo, typeText, macro, openApp, companion, switchProfile
    }
    private enum CodingKeys: String, CodingKey {
        case kind, id, label, value, steps, name, target, index, subtype, payload
    }

    init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        switch try c.decode(Kind.self, forKey: .kind) {
        case .none:
            self = .none
        case .fireMapping:
            self = .fireMapping(id: try c.decode(Int.self, forKey: .id),
                                 label: try c.decode(String.self, forKey: .label))
        case .keyCombo:
            self = .keyCombo(try c.decode(String.self, forKey: .value))
        case .typeText:
            self = .typeText(try c.decode(String.self, forKey: .value))
        case .macro:
            self = .macro(try c.decode([MacroStep].self, forKey: .steps))
        case .openApp:
            self = .openApp(name: try c.decode(String.self, forKey: .name),
                             target: try c.decode(TargetOS.self, forKey: .target))
        case .companion:
            self = .companion(subtype: try c.decode(CompanionSubtype.self, forKey: .subtype),
                               payload: try c.decode(String.self, forKey: .payload))
        case .switchProfile:
            self = .switchProfile(index: try c.decode(Int.self, forKey: .index))
        }
    }

    func encode(to encoder: Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        switch self {
        case .none:
            try c.encode(Kind.none, forKey: .kind)
        case .fireMapping(let id, let label):
            try c.encode(Kind.fireMapping, forKey: .kind)
            try c.encode(id, forKey: .id)
            try c.encode(label, forKey: .label)
        case .keyCombo(let k):
            try c.encode(Kind.keyCombo, forKey: .kind)
            try c.encode(k, forKey: .value)
        case .typeText(let t):
            try c.encode(Kind.typeText, forKey: .kind)
            try c.encode(t, forKey: .value)
        case .macro(let steps):
            try c.encode(Kind.macro, forKey: .kind)
            try c.encode(steps, forKey: .steps)
        case .openApp(let name, let target):
            try c.encode(Kind.openApp, forKey: .kind)
            try c.encode(name, forKey: .name)
            try c.encode(target, forKey: .target)
        case .companion(let subtype, let payload):
            try c.encode(Kind.companion, forKey: .kind)
            try c.encode(subtype, forKey: .subtype)
            try c.encode(payload, forKey: .payload)
        case .switchProfile(let index):
            try c.encode(Kind.switchProfile, forKey: .kind)
            try c.encode(index, forKey: .index)
        }
    }
}

struct DeckSlot: Codable, Identifiable, Equatable {
    let id: Int          // index within the grid, stable regardless of grid size changes
    var label: String
    var symbol: String   // SF Symbol name
    var tint: String      // named color, mapped to SwiftUI.Color at the view layer
    var action: ButtonAction

    static func empty(id: Int) -> DeckSlot {
        DeckSlot(id: id, label: "", symbol: "square.dashed", tint: "gray", action: .none)
    }
}

struct DeckLayout: Codable {
    var rows: Int
    var columns: Int
    var slots: [DeckSlot]

    static let presets: [(name: String, rows: Int, cols: Int)] = [
        ("2x4", 2, 4), ("2x5", 2, 5), ("3x5", 3, 5)
    ]

    static func makeDefault(rows: Int = 2, columns: Int = 4) -> DeckLayout {
        DeckLayout(rows: rows, columns: columns,
                   slots: (0..<(rows * columns)).map { DeckSlot.empty(id: $0) })
    }

    mutating func resize(rows newRows: Int, columns newCols: Int) {
        let newCount = newRows * newCols
        if newCount > slots.count {
            slots.append(contentsOf: (slots.count..<newCount).map { DeckSlot.empty(id: $0) })
        } else if newCount < slots.count {
            slots.removeLast(slots.count - newCount)
        }
        rows = newRows
        columns = newCols
    }
}
