import Foundation

public enum GolfLimits {
    public static let maxHoles = 18
    public static let holesPerNine = 9
    public static let maxNines = 4
    public static let maxTees = 6
    public static let maxPlayers = 4
    public static let maxPenaltiesPerHole = 8
    public static let maxCounter = 99
    public static let noNine: UInt8 = .max
    public static let defaultPlayerNames = ["Noah", "Player 2", "Player 3", "Player 4"]
}

public enum GolfField: Int, Codable, CaseIterable, Identifiable, Hashable, Sendable {
    public var id: Int { rawValue }
    case putts = 0
    case in100 = 1
    case out100 = 2

    public var displayName: String {
        switch self {
        case .putts: return "Putts"
        case .in100: return "In 100"
        case .out100: return "To Score Zone"
        }
    }

    public var next: GolfField {
        switch self {
        case .putts: return .in100
        case .in100: return .out100
        case .out100: return .putts
        }
    }
}

public enum GolfPenaltyKind: Int, Codable, CaseIterable, Sendable {
    case hazard = 0
    case ob = 1

    public var strokeCost: Int {
        switch self {
        case .hazard: return 1
        case .ob: return 2
        }
    }

    public var shortTag: String {
        switch self {
        case .hazard: return "H"
        case .ob: return "OB"
        }
    }

    public var displayName: String {
        switch self {
        case .hazard: return "Hazard (+1)"
        case .ob: return "OB (+2)"
        }
    }
}

public struct GolfPenaltyEvent: Equatable, Hashable, Codable, Sendable {
    public var field: GolfField
    public var kind: GolfPenaltyKind

    public init(field: GolfField, kind: GolfPenaltyKind) {
        self.field = field
        self.kind = kind
    }
}

public enum GolfFairwayState: UInt8, Codable, CaseIterable, Sendable {
    case none = 0
    case hit = 1
    case missed = 2

    public var next: GolfFairwayState {
        switch self {
        case .none: return .hit
        case .hit: return .missed
        case .missed: return .none
        }
    }

    public var shortLabel: String {
        switch self {
        case .none: return "—"
        case .hit: return "Hit"
        case .missed: return "Miss"
        }
    }
}

/// Bit-packed YYYY-MM-DD matching `GolfPaths.cpp`: `((year - 2000) << 9) | (month << 5) | day`.
public enum GolfDateCodec {
    public static func encode(year: Int, month: Int, day: Int) -> UInt16? {
        guard year >= 2000, year <= 2127, month >= 1, month <= 12 else { return nil }
        let maxDay = daysInMonth(year: year, month: month)
        guard day >= 1, day <= maxDay else { return nil }
        return UInt16(((year - 2000) << 9) | (month << 5) | day)
    }

    public static func decode(_ ymd: UInt16) -> (year: Int, month: Int, day: Int)? {
        guard ymd != 0 else { return nil }
        let year = 2000 + Int(ymd >> 9)
        let month = Int((ymd >> 5) & 0x0F)
        let day = Int(ymd & 0x1F)
        guard month >= 1, month <= 12, day >= 1, day <= daysInMonth(year: year, month: month) else {
            return nil
        }
        return (year, month, day)
    }

    public static func format(_ ymd: UInt16) -> String? {
        guard let parts = decode(ymd) else { return nil }
        return String(format: "%04d-%02d-%02d", parts.year, parts.month, parts.day)
    }

    public static func parse(_ string: String) -> UInt16? {
        let chars = Array(string)
        guard chars.count == 10, chars[4] == "-", chars[7] == "-" else { return nil }
        for idx in 0..<10 where idx != 4 && idx != 7 {
            guard chars[idx].isASCII, chars[idx].isNumber else { return nil }
        }
        guard let year = Int(String(chars[0..<4])),
              let month = Int(String(chars[5..<7])),
              let day = Int(String(chars[8..<10])) else { return nil }
        return encode(year: year, month: month, day: day)
    }

    public static func today(calendar: Calendar = .current, now: Date = Date()) -> UInt16 {
        let comps = calendar.dateComponents([.year, .month, .day], from: now)
        guard let y = comps.year, let m = comps.month, let d = comps.day,
              let encoded = encode(year: y, month: m, day: d) else { return 0 }
        return encoded
    }

    public static func daysInMonth(year: Int, month: Int) -> Int {
        switch month {
        case 1, 3, 5, 7, 8, 10, 12: return 31
        case 4, 6, 9, 11: return 30
        case 2:
            let leap = (year % 4 == 0) && ((year % 100 != 0) || (year % 400 == 0))
            return leap ? 29 : 28
        default: return 0
        }
    }
}

public struct GolfPlayerScore: Equatable, Codable, Sendable {
    public var putts: [Int]
    public var in100: [Int]
    public var out100: [Int]
    public var penalties: [[GolfPenaltyEvent]]
    public var fairways: [GolfFairwayState]
    public var bunkers: [Bool]

    public init(holeCount: Int = GolfLimits.maxHoles) {
        let count = max(0, min(holeCount, GolfLimits.maxHoles))
        self.putts = Array(repeating: 0, count: count)
        self.in100 = Array(repeating: 0, count: count)
        self.out100 = Array(repeating: 0, count: count)
        self.penalties = Array(repeating: [], count: count)
        self.fairways = Array(repeating: .none, count: count)
        self.bunkers = Array(repeating: false, count: count)
    }

    public func isEntered(hole: Int) -> Bool {
        guard hole >= 0, hole < in100.count, hole < out100.count else { return false }
        return in100[hole] + out100[hole] != 0
    }

    public func hazards(hole: Int) -> Int {
        guard hole >= 0, hole < penalties.count else { return 0 }
        return penalties[hole].filter { $0.kind == .hazard }.count
    }

    public func obs(hole: Int) -> Int {
        guard hole >= 0, hole < penalties.count else { return 0 }
        return penalties[hole].filter { $0.kind == .ob }.count
    }

    public func penaltyStrokes(hole: Int) -> Int {
        hazards(hole: hole) + obs(hole: hole) * 2
    }

    public func penalties(hole: Int, field: GolfField) -> [GolfPenaltyEvent] {
        guard hole >= 0, hole < penalties.count else { return [] }
        return penalties[hole].filter { $0.field == field }
    }
}

public struct GolfPlayer: Equatable, Codable, Sendable {
    public var name: String
    public var tee: String
    public var yards: [Int]
    public var score: GolfPlayerScore

    public var isEnabled: Bool { !tee.isEmpty }

    public init(
        name: String,
        tee: String = "",
        yards: [Int]? = nil,
        holeCount: Int = GolfLimits.maxHoles
    ) {
        self.name = name
        self.tee = tee
        self.yards = yards ?? Array(repeating: 0, count: max(0, min(holeCount, GolfLimits.maxHoles)))
        self.score = GolfPlayerScore(holeCount: holeCount)
    }
}

public struct GolfRound: Equatable, Codable, Identifiable, Sendable {
    public var id: String
    public var courseName: String
    public var dateYmd: UInt16
    public var holeCount: Int
    public var currentHole: Int
    public var currentPlayer: Int
    public var nines: [UInt8]
    public var nineNames: [String]
    public var par: [Int]
    public var si: [Int]
    public var hasSi: Bool
    public var players: [GolfPlayer]
    public var filename: String?

    public init(
        id: String = UUID().uuidString,
        courseName: String,
        dateYmd: UInt16 = GolfDateCodec.today(),
        holeCount: Int = 18,
        currentHole: Int = 0,
        currentPlayer: Int = 0,
        nines: [UInt8] = [0, 1],
        nineNames: [String] = [],
        par: [Int]? = nil,
        si: [Int]? = nil,
        hasSi: Bool = false,
        players: [GolfPlayer]? = nil,
        filename: String? = nil
    ) {
        self.id = id
        self.courseName = courseName
        self.dateYmd = dateYmd
        self.holeCount = holeCount
        self.currentHole = currentHole
        self.currentPlayer = currentPlayer
        self.nines = nines.count == 2 ? nines : [0, holeCount == 9 ? GolfLimits.noNine : 1]
        self.nineNames = nineNames
        self.par = par ?? Array(repeating: 0, count: holeCount)
        self.si = si ?? Array(repeating: 0, count: holeCount)
        self.hasSi = hasSi
        if let players, players.count == GolfLimits.maxPlayers {
            self.players = players
        } else {
            self.players = (0..<GolfLimits.maxPlayers).map { slot in
                GolfPlayer(name: GolfLimits.defaultPlayerNames[slot], tee: "", holeCount: holeCount)
            }
        }
        self.filename = filename
    }

    public var enabledPlayerSlots: [Int] {
        (0..<players.count).filter { players[$0].isEnabled }
    }

    public var dateString: String? {
        GolfDateCodec.format(dateYmd)
    }

    public func courseHoleNumber(for roundHole: Int) -> Int {
        let nineSlot = roundHole / GolfLimits.holesPerNine
        guard nineSlot < nines.count, nines[nineSlot] != GolfLimits.noNine else {
            return roundHole + 1
        }
        return Int(nines[nineSlot]) * GolfLimits.holesPerNine + (roundHole % GolfLimits.holesPerNine) + 1
    }
}

public struct GolfCourseNine: Equatable, Hashable, Codable, Sendable {
    public var name: String
    public var par: [Int]
    public var si: [Int]
    public var hasSi: Bool

    public init(name: String, par: [Int], si: [Int] = [], hasSi: Bool = false) {
        self.name = name
        self.par = par
        self.si = si
        self.hasSi = hasSi
    }

    public var totalPar: Int { par.reduce(0, +) }
}

public struct GolfCourseTee: Equatable, Hashable, Codable, Sendable {
    public var name: String
    public var hasYards: Bool
    public var yards: [[Int]]

    public init(name: String, hasYards: Bool = false, yards: [[Int]] = []) {
        self.name = name
        self.hasYards = hasYards
        self.yards = yards
    }

    public func totalYards(for nines: [Int]) -> Int {
        guard hasYards else { return 0 }
        return nines.reduce(0) { sum, idx in
            guard idx >= 0, idx < yards.count else { return sum }
            return sum + yards[idx].reduce(0, +)
        }
    }
}

public struct GolfCourse: Equatable, Hashable, Codable, Identifiable, Sendable {
    public var id: String { name }
    public var name: String
    public var mapsDir: String?
    public var nines: [GolfCourseNine]
    public var tees: [GolfCourseTee]
    public var isBuiltIn: Bool

    public init(
        name: String,
        mapsDir: String? = nil,
        nines: [GolfCourseNine],
        tees: [GolfCourseTee],
        isBuiltIn: Bool = false
    ) {
        self.name = name
        self.mapsDir = mapsDir
        self.nines = nines
        self.tees = tees
        self.isBuiltIn = isBuiltIn
    }

    public var holeCount: Int { nines.count * GolfLimits.holesPerNine }

    public var defaultPar: Int {
        nines.prefix(2).reduce(0) { $0 + $1.totalPar }
    }

    public var defaultTeeName: String {
        if tees.contains(where: { $0.name == "Blue" }) { return "Blue" }
        if tees.contains(where: { $0.name == "White" }) { return "White" }
        return tees.first?.name ?? "Blue"
    }

    public func tee(named name: String) -> GolfCourseTee? {
        tees.first { $0.name == name }
    }
}

public enum GolfBuiltInCourses {
    public static let all: [GolfCourse] = [
        GolfCourse(
            name: "Sanyang Golf Club",
            nines: [
                GolfCourseNine(
                    name: "Out",
                    par: [4, 5, 3, 4, 5, 3, 4, 4, 4],
                    si: [15, 7, 13, 11, 9, 17, 3, 1, 5],
                    hasSi: true
                ),
                GolfCourseNine(
                    name: "In",
                    par: [4, 4, 5, 3, 4, 4, 4, 3, 5],
                    si: [6, 12, 18, 16, 10, 14, 2, 4, 8],
                    hasSi: true
                ),
            ],
            tees: [
                GolfCourseTee(
                    name: "Blue",
                    hasYards: true,
                    yards: [
                        [325, 510, 144, 290, 510, 170, 427, 430, 390],
                        [400, 395, 520, 175, 365, 375, 385, 165, 490],
                    ]
                ),
                GolfCourseTee(
                    name: "White",
                    hasYards: true,
                    yards: [
                        [310, 470, 122, 265, 490, 153, 389, 371, 340],
                        [360, 360, 495, 150, 332, 350, 370, 156, 470],
                    ]
                ),
            ],
            isBuiltIn: true
        ),
        GolfCourse(
            name: "MoganShan Gowin",
            nines: [
                GolfCourseNine(name: "Out", par: [4, 3, 4, 4, 5, 3, 4, 5, 4]),
                GolfCourseNine(name: "In", par: [4, 5, 3, 4, 4, 4, 3, 4, 5]),
            ],
            tees: [
                GolfCourseTee(
                    name: "Blue",
                    hasYards: true,
                    yards: [
                        [318, 137, 326, 403, 512, 168, 326, 530, 380],
                        [416, 502, 150, 285, 373, 388, 135, 352, 531],
                    ]
                ),
            ],
            isBuiltIn: true
        ),
        GolfCourse(
            name: "Pebble Beach",
            nines: [
                GolfCourseNine(name: "Out", par: [4, 5, 4, 4, 3, 5, 3, 4, 4]),
                GolfCourseNine(name: "In", par: [4, 4, 3, 4, 5, 4, 4, 3, 5]),
            ],
            tees: [GolfCourseTee(name: "Blue")],
            isBuiltIn: true
        ),
        GolfCourse(
            name: "Template course",
            nines: [
                GolfCourseNine(name: "Out", par: Array(repeating: 0, count: 9)),
                GolfCourseNine(name: "In", par: Array(repeating: 0, count: 9)),
            ],
            tees: [GolfCourseTee(name: "Blue"), GolfCourseTee(name: "White")],
            isBuiltIn: true
        ),
    ]
}
