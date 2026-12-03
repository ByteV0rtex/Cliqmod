//
//  CompanionMenuView.swift
//  Cliqmod
//
//  Created by ByteV0rtex on 23.07.2026.
//


import SwiftUI

struct CompanionMenuView: View {
    var serial: SerialConnection
    @State private var showDiagnostics = false
    @State private var showSecrets = false
    @AppStorage(CompanionActionExecutor.allowAppleScriptKey) private var allowAppleScript = false

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 6) {
                Circle()
                    .fill(serial.isConnected ? Color.green : Color.orange)
                    .frame(width: 8, height: 8)
                Text(serial.isConnected ? "Connected" : "Searching for Cliqmod...")
                    .font(.headline)
            }

            Text(serial.statusDetail)
                .font(.caption)
                .foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)

            if let heartbeat = serial.lastHeartbeat {
                Divider()
                LabeledContent("Firmware", value: "v\(heartbeat.firmware)")
                LabeledContent("Profile", value: heartbeat.profileName)
            }

            if let info = serial.deviceInfo {
                Divider()
                // Needed to pair the phone app / web page (every API call must carry it)
                // and to join the brain's setup WiFi. Hidden until asked for.
                DisclosureGroup("Pairing", isExpanded: $showSecrets) {
                    VStack(alignment: .leading, spacing: 4) {
                        LabeledContent("Pairing code", value: info.pairingCode)
                            .textSelection(.enabled)
                        LabeledContent("Setup WiFi", value: info.apSsid)
                        LabeledContent("WiFi password", value: info.apPassword)
                            .textSelection(.enabled)
                        LabeledContent("Address", value: info.mode == "sta" ? "\(info.hostname) (\(info.ip))" : info.ip)
                    }
                    .font(.caption.monospaced())
                    .padding(.top, 4)
                }
                .font(.caption)
            }

            if let action = serial.lastAction {
                Divider()
                Text("Last action").font(.caption).foregroundStyle(.secondary)
                Text("\(action.subtype): \(action.payload)")
                    .font(.caption.monospaced())
                    .lineLimit(2)
                if let result = serial.lastActionResult {
                    Text(result).font(.caption2).foregroundStyle(.secondary).lineLimit(2)
                }
            }

            Divider()

            Toggle("Allow AppleScript actions", isOn: $allowAppleScript)
                .font(.caption)
            if allowAppleScript {
                Text("Any AppleScript mapped on the brain will run on this Mac with your permissions — including shell commands. Only enable this if you trust every mapping.")
                    .font(.caption2)
                    .foregroundStyle(.orange)
                    .fixedSize(horizontal: false, vertical: true)
            }

            Divider()

            DisclosureGroup("Diagnostics", isExpanded: $showDiagnostics) {
                VStack(alignment: .leading, spacing: 8) {
                    if serial.discoveredPorts.isEmpty {
                        Text("No USB serial ports found.")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    } else {
                        Text("Serial ports")
                            .font(.caption.weight(.semibold))
                        // Manual override matters because an ESP32-S3 exposes two ports
                        // (native USB and the UART bridge) and only one carries our
                        // protocol output — auto-probing usually finds it, but this is
                        // the escape hatch when it doesn't.
                        Picker("Port", selection: Binding(
                            get: { serial.manualPortOverride ?? "auto" },
                            set: { serial.manualPortOverride = $0 == "auto" ? nil : $0 }
                        )) {
                            Text("Auto").tag("auto")
                            ForEach(serial.discoveredPorts, id: \.self) { path in
                                Text((path as NSString).lastPathComponent).tag(path)
                            }
                        }
                        .labelsHidden()
                    }

                    LabeledContent("Lines seen", value: "\(serial.linesSeenOnCurrentPort)")

                    if let raw = serial.lastRawLine {
                        Text("Last line received")
                            .font(.caption.weight(.semibold))
                        Text(raw)
                            .font(.system(size: 10).monospaced())
                            .lineLimit(3)
                            .textSelection(.enabled)
                            .foregroundStyle(.secondary)
                    } else {
                        Text("Nothing received yet on this port.")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    }
                }
                .padding(.top, 6)
            }
            .font(.caption)

            Divider()

            Button("Quit Cliqmod Companion") {
                NSApplication.shared.terminate(nil)
            }
        }
        .padding(14)
        .frame(width: 300)
        .task {
            // Normally already started from applicationDidFinishLaunching — start() is
            // idempotent, so this is just a harmless backstop.
            serial.start()
        }
    }
}   
