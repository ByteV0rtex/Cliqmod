//
//  CliqmodClient.swift
//  Cliqmod
//
//  Created by ByteV0rtex on 18.07.2026.
//

import Foundation

/// Wraps every call to the brain's REST API. One actor so requests are naturally
/// serialized — matters here because the brain is a single-threaded ESP32 web server,
/// not a beefy backend that shrugs off concurrent requests.
///
/// Point `baseURL` at `http://192.168.4.1` (the brain's own setup-AP address) or
/// `http://cliqmod.local` once it's joined your home WiFi — that's the default now that
/// testing has moved to real hardware. Switch back to `http://localhost:8080` only when
/// running against mock-server.js in the simulator.
actor CliqmodClient {
    private(set) var baseURL: URL

    /// The brain's 6-character pairing code (shown on its display, in the Mac companion
    /// app and in the serial log). Firmware 0.5.0+ rejects every /api call without it —
    /// before that, anything on the same WiFi (or a web page doing DNS rebinding) could
    /// fire keystrokes and AppleScript on the computer the brain is plugged into.
    private var token: String?

    init(baseURL: URL = URL(string: "http://192.168.4.1")!, token: String? = nil) {
        self.baseURL = baseURL
        self.token = token
    }

    func updateToken(_ newToken: String?) {
        token = newToken
    }

    /// Called when the brain's reachable address changes — e.g. after a successful
    /// WiFi join, it restarts and moves from its own fixed AP address to whatever IP
    /// DHCP assigns it on the home network. Needs to be a method rather than a plain
    /// external assignment since baseURL is actor-isolated state.
    func updateBaseURL(_ newURL: URL) {
        baseURL = newURL
    }

    enum ClientError: LocalizedError {
        case unauthorized              // missing / wrong pairing code
        case locked                    // too many wrong codes — the brain waits 30 s
        case badStatus(Int, String?)   // any other non-2xx, with the brain's error text
        case decoding(Error)

        var errorDescription: String? {
            switch self {
            case .unauthorized:            return "Pairing code required"
            case .locked:                  return "Too many wrong pairing codes — wait 30 seconds"
            case .badStatus(let code, let msg): return msg ?? "The brain answered HTTP \(code)"
            case .decoding:                return "Unexpected response from the brain"
            }
        }
    }

    /// Short timeouts, deliberately. URLSession.shared defaults to 60s per request,
    /// which is catastrophic here: the app probes two candidate addresses in sequence,
    /// so one unreachable host could stall a poll cycle for a full minute and two could
    /// stall it for two. That's what made the pairing screen look frozen after the brain
    /// reset back to AP mode while the app still had the old address saved.
    ///
    /// The brain is a device on the same LAN — it either answers in well under a second
    /// or it isn't reachable at all, so waiting longer never produces a better outcome.
    private let session: URLSession = {
        let config = URLSessionConfiguration.default
        config.timeoutIntervalForRequest = 3
        config.timeoutIntervalForResource = 6
        // Don't let a cached response mask a device that's actually gone.
        config.requestCachePolicy = .reloadIgnoringLocalCacheData
        return URLSession(configuration: config)
    }()

    // MARK: - Reads

    func fetchState() async throws -> CliqmodState {
        try await get("/api/state")
    }

    func fetchSources() async throws -> [SourceEntry] {
        let response: SourcesResponse = try await get("/api/sources")
        return response.sources
    }

    // MARK: - Writes

    @discardableResult
    func setProfile(_ index: Int) async throws -> OkResponse {
        try await post("/api/profile", body: SetProfileRequest(index: index))
    }

    @discardableResult
    func saveMappings(profile: Int, mappings: [MappingPayload]) async throws -> OkResponse {
        try await post("/api/mappings", body: SaveMappingsRequest(profile: profile, mappings: mappings))
    }

    @discardableResult
    func rescan() async throws -> OkResponse {
        try await post("/api/rescan")
    }

    /// Fires a single existing mapping by id, or an ad-hoc action never stored anywhere.
    /// A "macro" is just several of these in a row — see `MacroRunner` below.
    @discardableResult
    func trigger(_ request: TriggerRequest) async throws -> OkResponse {
        try await post("/api/trigger", body: request)
    }

    @discardableResult
    func joinWifi(ssid: String, password: String) async throws -> WifiJoinResponse {
        try await post("/api/wifi/join", body: WifiJoinRequest(ssid: ssid, password: password))
    }

    @discardableResult
    func forgetWifi() async throws -> OkResponse {
        try await post("/api/wifi/forget")
    }

    // MARK: - Low-level helpers

    private func authorized(_ request: URLRequest) -> URLRequest {
        var r = request
        if let token, !token.isEmpty { r.setValue(token, forHTTPHeaderField: "X-Cliqmod-Token") }
        return r
    }

    private func get<T: Decodable>(_ path: String) async throws -> T {
        let request = authorized(URLRequest(url: baseURL.appendingPathComponent(path)))
        let (data, response) = try await session.data(for: request)
        try Self.checkStatus(response, data: data)
        do { return try JSONDecoder().decode(T.self, from: data) }
        catch { throw ClientError.decoding(error) }
    }

    private func post<Body: Encodable, T: Decodable>(_ path: String, body: Body?) async throws -> T {
        var request = URLRequest(url: baseURL.appendingPathComponent(path))
        request.httpMethod = "POST"
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        if let body {
            request.httpBody = try JSONEncoder().encode(body)
        }
        let (data, response) = try await session.data(for: authorized(request))
        try Self.checkStatus(response, data: data)
        do { return try JSONDecoder().decode(T.self, from: data) }
        catch { throw ClientError.decoding(error) }
    }

    /// For endpoints that take no request body at all (rescan, forget).
    private func post<T: Decodable>(_ path: String) async throws -> T {
        try await post(path, body: Optional<Data>.none)
    }

    private static func checkStatus(_ response: URLResponse, data: Data) throws {
        guard let http = response as? HTTPURLResponse else { return }
        // /api/wifi/join deliberately returns 200 even on a failed join (the failure is
        // in the JSON body's `ok`/`error` fields, not the HTTP status).
        switch http.statusCode {
        case 200...299: return
        case 401:       throw ClientError.unauthorized
        case 429:       throw ClientError.locked
        default:
            // e.g. a 500 from /api/mappings when the change couldn't be written to flash
            let message = (try? JSONDecoder().decode(ErrorResponse.self, from: data))?.error
            throw ClientError.badStatus(http.statusCode, message)
        }
    }
}

/// Runs a sequence of MacroSteps by calling CliqmodClient.trigger(...) for each key/type
/// step and Task.sleep for each wait step. This is the entire "macro" implementation —
/// deliberately just a client-side loop over ordinary trigger calls, so the firmware
/// never needed a sequence/macro concept of its own.
enum MacroRunner {
    static func run(_ steps: [MacroStep], using client: CliqmodClient) async throws {
        for step in steps {
            switch step {
            case .key(let combo):
                try await client.trigger(.adHoc(keycombo: combo, isString: false))
            case .type(let text):
                try await client.trigger(.adHoc(keycombo: text, isString: true))
            case .wait(let ms):
                try await Task.sleep(nanoseconds: UInt64(ms) * 1_000_000)
            }
        }
    }
}
