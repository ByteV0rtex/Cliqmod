//
//  RawSerialPort.swift
//  Cliqmod
//
//  Created by ByteV0rtex on 23.07.2026.
//


import Foundation
import Darwin

/// Raw POSIX serial port I/O. Deliberately NOT actor-isolated — it owns a dedicated
/// background GCD queue for all reading/state access, and callbacks fire on that same
/// queue. Callers (see SerialConnection) are responsible for hopping to whatever
/// actor/thread they need when handling those callbacks.
///
/// Kept separate from SerialConnection (the @MainActor @Observable app-facing wrapper)
/// specifically to avoid mixing actor-isolated state with a background-queue-driven
/// read loop — that combination is exactly what tends to trip Swift's strict
/// concurrency checking.
final class RawSerialPort {
    private var fileDescriptor: Int32 = -1
    private var readSource: DispatchSourceRead?
    private var lineBuffer = Data()
    private var closedReported = false
    private let queue = DispatchQueue(label: "cliqmod.serial.port")

    /// A line longer than this without a newline is garbage (wrong baud / wrong device);
    /// drop it instead of buffering forever.
    private static let maxLineBytes = 8 * 1024

    /// Fires on `queue`, not the main thread — hop explicitly if you need MainActor.
    var onLine: ((String) -> Void)?
    var onClosed: (() -> Void)?

    @discardableResult
    func open(path: String) -> Bool {
        queue.sync {
            // O_NONBLOCK: a plain blocking open() on a tty can hang waiting for carrier,
            // and the read source below expects non-blocking reads anyway.
            let fd = Darwin.open(path, O_RDWR | O_NOCTTY | O_NONBLOCK)
            guard fd >= 0 else { return false }
            closedReported = false

            var options = termios()
            tcgetattr(fd, &options)
            cfmakeraw(&options)
            cfsetspeed(&options, speed_t(B115200))
            options.c_cflag |= tcflag_t(CLOCAL | CREAD)
            tcsetattr(fd, TCSANOW, &options)

            fileDescriptor = fd

            let source = DispatchSource.makeReadSource(fileDescriptor: fd, queue: queue)
            source.setEventHandler { [weak self] in
                self?.readAvailable()
            }
            source.setCancelHandler {
                Darwin.close(fd)
            }
            source.resume()
            readSource = source
            return true
        }
    }

    func close() {
        queue.sync {
            readSource?.cancel()
            readSource = nil
            fileDescriptor = -1
            lineBuffer.removeAll()
        }
    }

    private func readAvailable() {
        var buffer = [UInt8](repeating: 0, count: 1024)
        let bytesRead = Darwin.read(fileDescriptor, &buffer, buffer.count)
        guard bytesRead > 0 else {
            if bytesRead < 0 && (errno == EAGAIN || errno == EINTR) { return }
            // EOF or a real error (ENXIO when the brain is unplugged). Bug fix: errors
            // used to be ignored and EOF reported without stopping the read source,
            // which keeps firing for a dead descriptor — a 100% CPU spin on this queue
            // until the main actor got around to closing the port.
            readSource?.cancel()
            readSource = nil
            fileDescriptor = -1
            if !closedReported {
                closedReported = true
                onClosed?()
            }
            return
        }
        lineBuffer.append(Data(buffer[0..<bytesRead]))
        if lineBuffer.count > Self.maxLineBytes && lineBuffer.firstIndex(of: 0x0A) == nil {
            lineBuffer.removeAll()
        }
        while let newlineIndex = lineBuffer.firstIndex(of: 0x0A) {
            let lineData = lineBuffer[..<newlineIndex]
            lineBuffer.removeSubrange(...newlineIndex)
            if let line = String(data: lineData, encoding: .utf8) {
                onLine?(line.trimmingCharacters(in: .whitespacesAndNewlines))
            }
        }
    }

    /// The brain's native USB CDC port typically shows up as `cu.usbmodemXXXX` on
    /// macOS. `cu.usbserial`/`cu.wchusbserial` are included as a fallback in case a
    /// different USB-serial chip is ever used instead of the S3's native USB.
    static func findCandidatePorts() -> [String] {
        let entries = (try? FileManager.default.contentsOfDirectory(atPath: "/dev")) ?? []
        return entries
            .filter {
                $0.hasPrefix("cu.usbmodem") || $0.hasPrefix("cu.usbserial") || $0.hasPrefix("cu.wchusbserial")
            }
            .sorted()
            .map { "/dev/" + $0 }
    }
}