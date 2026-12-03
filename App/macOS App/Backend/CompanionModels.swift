//
//  CompanionModels.swift
//  Cliqmod
//
//  Created by ByteV0rtex on 23.07.2026.
//


import Foundation

/// Matches SERIAL_PROTOCOL.md exactly — sent every ~2s, the app's only signal that a
/// brain is actually on the other end of the serial line.
struct HeartbeatMessage: Codable {
    let type: String
    let firmware: String
    let activeProfile: Int
    let profileName: String
}

/// Matches SERIAL_PROTOCOL.md — fired whenever a mapping with an ACTION_COMPANION
/// action executes, from either a physical module event or /api/trigger.
struct CompanionActionMessage: Codable {
    let type: String
    let requestId: Int
    let subtype: String   // "openApp" | "runShortcut" | "runAppleScript"
    let payload: String
}

/// Matches SERIAL_PROTOCOL.md — sent at boot and every ~10 s. Carries what the user needs
/// to pair a phone (the brain's API pairing code) and to join its setup WiFi (the AP
/// password, unique per brain). It's only sent over USB, i.e. to someone with physical
/// access, which is what makes it OK to show here.
struct DeviceInfoMessage: Codable {
    let type: String
    let firmware: String
    let mode: String          // "ap" | "sta"
    let ip: String
    let hostname: String
    let apSsid: String
    let apPassword: String
    let pairingCode: String
}
