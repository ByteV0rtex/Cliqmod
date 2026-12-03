//
//  CompanionActionExecutor.swift
//  Cliqmod
//
//  Created by ByteV0rtex on 23.07.2026.
//


import Foundation

/// Executes a companion_action message. Uses /usr/bin/open and /usr/bin/shortcuts via
/// Process rather than NSWorkspace's newer openApplication API — the newer API needs a
/// resolved bundle URL (not just a display name) and has a history of permission
/// quirks for exactly this "helper tool launches another app" use case; the `open`
/// CLI already does name resolution the same way Spotlight does, reliably.
///
/// IMPORTANT: this requires App Sandbox to be OFF for this target. A sandboxed app
/// cannot launch arbitrary executables via Process at all, regardless of entitlements —
/// there's no capability that allows it. Since this is a personal utility talking to
/// your own hardware, not something distributed via the App Store, disable App Sandbox
/// in Signing & Capabilities rather than trying to work around it.
///
/// SECURITY: whatever reaches this over USB serial is executed on this Mac. A
/// `runAppleScript` payload is arbitrary code (AppleScript can `do shell script`), and on
/// firmware before 0.5.0 anyone on the brain's WiFi could store or trigger one without
/// any authentication. So:
///   - AppleScript only runs when the user has switched it on in the menu (off by default).
///   - App and Shortcut names are validated before they're handed to a command line tool.
enum CompanionActionExecutor {
    static let allowAppleScriptKey = "allowAppleScript"

    /// The firmware's action payload buffer holds 63 characters.
    private static let maxPayloadLength = 63

    /// Returns a short human-readable result for the menu.
    @discardableResult
    static func execute(_ message: CompanionActionMessage) -> String {
        switch message.subtype {
        case "openApp":
            guard let name = validatedName(message.payload) else { return "Rejected: invalid app name" }
            return run("/usr/bin/open", ["-a", name])
        case "runShortcut":
            guard let name = validatedName(message.payload) else { return "Rejected: invalid Shortcut name" }
            return run("/usr/bin/shortcuts", ["run", name])
        case "runAppleScript":
            guard UserDefaults.standard.bool(forKey: allowAppleScriptKey) else {
                return "Blocked: AppleScript is turned off (enable it in this menu)"
            }
            return runAppleScript(message.payload)
        default:
            return "Ignored unknown action type"
        }
    }

    /// App / Shortcut names: printable, bounded, and never starting with "-" so they can't
    /// be read as a command line option by `open` or `shortcuts`.
    private static func validatedName(_ raw: String) -> String? {
        let name = raw.trimmingCharacters(in: .whitespaces)
        guard !name.isEmpty,
              name.count <= maxPayloadLength,
              !name.hasPrefix("-"),
              !name.unicodeScalars.contains(where: { CharacterSet.controlCharacters.contains($0) })
        else { return nil }
        return name
    }

    /// Requires the user to grant Automation permission the first time (standard
    /// macOS prompt, worded by NSAppleEventsUsageDescription in the target settings).
    private static func runAppleScript(_ source: String) -> String {
        var error: NSDictionary?
        guard let script = NSAppleScript(source: source) else {
            return "AppleScript didn't compile"
        }
        script.executeAndReturnError(&error)
        if let error {
            return "AppleScript error: \(error[NSAppleScript.errorMessage] ?? error)"
        }
        return "Ran AppleScript"
    }

    private static func run(_ executablePath: String, _ arguments: [String]) -> String {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: executablePath)
        task.arguments = arguments
        do {
            try task.run()
            return "Ran \((executablePath as NSString).lastPathComponent) \(arguments.joined(separator: " "))"
        } catch {
            return "Failed to run \(executablePath): \(error.localizedDescription)"
        }
    }
}
