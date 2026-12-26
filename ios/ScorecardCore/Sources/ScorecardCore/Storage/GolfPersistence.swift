import Foundation

public struct CardEdition: Codable, Equatable, Sendable {
    public let number: Int
    public let themeID: String
}

public struct ArchivedRoundEntry: Equatable, Identifiable, Sendable {
    public var id: String { filename }
    public let filename: String
    public let round: GolfRound
    public let edition: CardEdition?

    public init(filename: String, round: GolfRound, edition: CardEdition? = nil) {
        self.filename = filename
        self.round = round
        self.edition = edition
    }
}

public struct PlayerHistoryGroup: Equatable, Identifiable, Sendable {
    public var id: String { name }
    public let name: String
    public let rounds: [(entry: ArchivedRoundEntry, slot: Int)]

    public static func == (lhs: PlayerHistoryGroup, rhs: PlayerHistoryGroup) -> Bool {
        lhs.name == rhs.name &&
            lhs.rounds.count == rhs.rounds.count &&
            zip(lhs.rounds, rhs.rounds).allSatisfy { $0.entry == $1.entry && $0.slot == $1.slot }
    }
}

/// File-backed store using the exact X4 Pro JSON v6 round files and v2 course files.
public final class GolfLocalStore: @unchecked Sendable {
    public let rootURL: URL
    private let fm = FileManager.default

    public var activeRoundURL: URL { rootURL.appendingPathComponent("state.json") }
    public var roundsDirectory: URL { rootURL.appendingPathComponent("rounds", isDirectory: true) }
    public var coursesDirectory: URL { rootURL.appendingPathComponent("courses", isDirectory: true) }

    public init(rootURL: URL) {
        self.rootURL = rootURL
        try? fm.createDirectory(at: roundsDirectory, withIntermediateDirectories: true)
        try? fm.createDirectory(at: coursesDirectory, withIntermediateDirectories: true)
    }

    public static func defaultDocumentsStore() -> GolfLocalStore {
        let base = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask).first
            ?? FileManager.default.temporaryDirectory
        return GolfLocalStore(rootURL: base.appendingPathComponent("golf", isDirectory: true))
    }

    // MARK: - Active Round

    public func loadActiveRound() -> GolfRound? {
        guard let data = try? Data(contentsOf: activeRoundURL) else { return nil }
        return try? GolfJsonCodec.decodeRound(data, filename: nil)
    }

    public func saveActiveRound(_ round: GolfRound) throws {
        try fm.createDirectory(at: rootURL, withIntermediateDirectories: true)
        let data = try GolfJsonCodec.encodeRoundV6(round, includeCursor: true)
        try data.write(to: activeRoundURL, options: .atomic)
    }

    public func clearActiveRound() {
        try? fm.removeItem(at: activeRoundURL)
    }

    // MARK: - Archived Rounds

    // Keep presentation metadata outside the firmware-compatible rounds directory.
    private struct Editions: Codable {
        var lastNumber = 0
        var cards: [String: CardEdition] = [:]
    }

    private var editionsURL: URL { rootURL.appendingPathComponent("card-editions.json") }

    private func loadEditions() throws -> Editions {
        guard fm.fileExists(atPath: editionsURL.path) else { return Editions() }
        return try JSONDecoder().decode(Editions.self, from: Data(contentsOf: editionsURL))
    }

    public func listArchivedRounds() -> [ArchivedRoundEntry] {
        guard let files = try? fm.contentsOfDirectory(
            at: roundsDirectory,
            includingPropertiesForKeys: nil,
            options: [.skipsHiddenFiles]
        ) else { return [] }

        let jsonFiles = files
            .filter { $0.pathExtension.lowercased() == "json" }
            .sorted { $0.lastPathComponent > $1.lastPathComponent }

        let editions = try? loadEditions()
        var entries: [ArchivedRoundEntry] = []
        for url in jsonFiles {
            guard let data = try? Data(contentsOf: url),
                  let round = try? GolfJsonCodec.decodeRound(data, filename: url.lastPathComponent) else {
                continue
            }
            entries.append(ArchivedRoundEntry(filename: url.lastPathComponent, round: round,
                                              edition: editions?.cards[url.lastPathComponent]))
        }
        return entries
    }

    @discardableResult
    public func archiveRound(_ round: GolfRound, replacingFilename: String? = nil,
                             themeID: String? = nil) throws -> ArchivedRoundEntry {
        try fm.createDirectory(at: roundsDirectory, withIntermediateDirectories: true)
        let existing = replacingFilename.flatMap { $0.isEmpty ? nil : $0 }
        let filename = existing ?? nextRoundFilename(for: round.courseName)
        var copy = round
        copy.filename = filename
        let data = try GolfJsonCodec.encodeRoundV6(copy, includeCursor: false)
        // An unreadable sidecar must never prevent a score from being saved or edited.
        var edition: CardEdition?
        if var editions = try? loadEditions() {
            if existing != nil {
                edition = editions.cards[filename]
            } else if let themeID, editions.lastNumber < Int.max {
                editions.lastNumber += 1
                edition = CardEdition(number: editions.lastNumber, themeID: themeID)
                editions.cards[filename] = edition
                try JSONEncoder().encode(editions).write(to: editionsURL, options: .atomic)
            } else if editions.cards.removeValue(forKey: filename) != nil {
                try JSONEncoder().encode(editions).write(to: editionsURL, options: .atomic)
            }
        }
        try data.write(to: roundsDirectory.appendingPathComponent(filename), options: .atomic)
        return ArchivedRoundEntry(filename: filename, round: copy, edition: edition)
    }

    public func deleteArchivedRound(filename: String) throws {
        let url = roundsDirectory.appendingPathComponent(filename)
        if fm.fileExists(atPath: url.path) {
            try fm.removeItem(at: url)
        }
        if var editions = try? loadEditions(), editions.cards.removeValue(forKey: filename) != nil {
            try JSONEncoder().encode(editions).write(to: editionsURL, options: .atomic)
        }
    }

    /// Removes one player from an archived round; deletes the round file if it was the last enabled player.
    public func removePlayer(slot: Int, from filename: String) throws {
        let url = roundsDirectory.appendingPathComponent(filename)
        let data = try Data(contentsOf: url)
        var round = try GolfJsonCodec.decodeRound(data, filename: filename)
        guard GolfRules.disablePlayer(&round, slot: slot) else { return }
        if round.enabledPlayerSlots.isEmpty {
            try deleteArchivedRound(filename: filename)
        } else {
            _ = try archiveRound(round, replacingFilename: filename)
        }
    }

    // MARK: - Courses

    public func listCourses() -> [GolfCourse] {
        var custom: [GolfCourse] = []
        if let files = try? fm.contentsOfDirectory(
            at: coursesDirectory,
            includingPropertiesForKeys: nil,
            options: [.skipsHiddenFiles]
        ) {
            for url in files.sorted(by: { $0.lastPathComponent < $1.lastPathComponent })
                where url.pathExtension.lowercased() == "json" {
                if let data = try? Data(contentsOf: url),
                   let course = try? GolfJsonCodec.decodeCourse(data) {
                    custom.append(course)
                }
            }
        }
        var seen = Set(custom.map(\.name))
        var merged = custom
        for builtIn in GolfBuiltInCourses.all where !seen.contains(builtIn.name) {
            seen.insert(builtIn.name)
            merged.append(builtIn)
        }
        return merged
    }

    @discardableResult
    public func saveCourse(_ course: GolfCourse) throws -> URL {
        try fm.createDirectory(at: coursesDirectory, withIntermediateDirectories: true)
        let slug = Self.slug(for: course.name)
        let url = coursesDirectory.appendingPathComponent("\(slug).json")
        let data = try GolfJsonCodec.encodeCourseV2(course)
        try data.write(to: url, options: .atomic)
        return url
    }

    /// Up to 5 distinct most-recently-played courses, newest first, resolved against available courses.
    public func recentCourses(limit: Int = 5, archived: [ArchivedRoundEntry]? = nil, courses: [GolfCourse]? = nil) -> [GolfCourse] {
        let allArchived = archived ?? listArchivedRounds()
        let available = courses ?? listCourses()
        let byName = Dictionary(uniqueKeysWithValues: available.map { ($0.name, $0) })
        var result: [GolfCourse] = []
        var seen = Set<String>()
        for entry in allArchived {
            let name = entry.round.courseName
            guard !seen.contains(name), let course = byName[name] else { continue }
            seen.insert(name)
            result.append(course)
            if result.count >= limit { break }
        }
        return result
    }

    public func playerHistoryGroups(archived: [ArchivedRoundEntry]? = nil) -> [PlayerHistoryGroup] {
        let all = archived ?? listArchivedRounds()
        var order: [String] = []
        var buckets: [String: [(entry: ArchivedRoundEntry, slot: Int)]] = [:]
        for entry in all {
            for slot in entry.round.enabledPlayerSlots {
                let name = entry.round.players[slot].name
                if buckets[name] == nil { order.append(name) }
                buckets[name, default: []].append((entry, slot))
            }
        }
        return order.map { PlayerHistoryGroup(name: $0, rounds: buckets[$0] ?? []) }
    }

    // MARK: - Filenames (matching `GolfPaths.cpp`)

    public static func slug(for courseName: String) -> String {
        var result = ""
        var separatorPending = false
        for scalar in courseName.unicodeScalars {
            let ascii = scalar.value
            let isAlnum = (ascii >= 97 && ascii <= 122) || (ascii >= 65 && ascii <= 90) || (ascii >= 48 && ascii <= 57)
            if !isAlnum {
                separatorPending = !result.isEmpty
                continue
            }
            if separatorPending && result.count < 40 {
                result.append("-")
            }
            separatorPending = false
            if result.count >= 40 { break }
            let lower = (ascii >= 65 && ascii <= 90) ? UnicodeScalar(ascii + 32)! : scalar
            result.append(Character(lower))
        }
        while result.last == "-" { result.removeLast() }
        return result.isEmpty ? "course" : result
    }

    private func nextRoundFilename(for courseName: String) -> String {
        let existing = (try? fm.contentsOfDirectory(atPath: roundsDirectory.path)) ?? []
        var maxSeq = 0
        for name in existing where name.hasPrefix("round-") {
            let afterPrefix = name.dropFirst("round-".count)
            if let seq = Int(afterPrefix.prefix(4)) {
                maxSeq = max(maxSeq, seq)
            }
        }
        let seq = min(maxSeq + 1, 9999)
        let slug = Self.slug(for: courseName)
        var candidate = String(format: "round-%04d-%@.json", seq, slug)
        var suffix = 2
        while fm.fileExists(atPath: roundsDirectory.appendingPathComponent(candidate).path) {
            candidate = String(format: "round-%04d-%@-%d.json", seq, slug, suffix)
            suffix += 1
        }
        return candidate
    }
}
