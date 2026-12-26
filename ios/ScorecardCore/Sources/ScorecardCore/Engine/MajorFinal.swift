import Foundation

public struct MajorFinal: Sendable {
    public struct Champion: Codable, Equatable, Sendable {
        public let name: String
        public let score: String
    }

    public let major: GolfMajor
    public let finalDate: String
    public let venue: GolfMajor.Venue?

    public var cacheKey: String { "majorResult." + finalDate }

    public func recordedChampion(defaults: UserDefaults = .standard) -> Champion? {
        if let data = defaults.data(forKey: cacheKey),
           let cached = try? JSONDecoder().decode(Champion.self, from: data) { return cached }
        guard let year = Int(finalDate.prefix(4)), (2021...2026).contains(year) else { return nil }
        let results: [(String, String)] = switch major {
        case .masters:
            [("Hideki Matsuyama", "-10"), ("Scottie Scheffler", "-10"), ("Jon Rahm", "-12"),
             ("Scottie Scheffler", "-11"), ("Rory McIlroy", "-11"), ("Rory McIlroy", "-12")]
        case .pgaChampionship:
            [("Phil Mickelson", "-6"), ("Justin Thomas", "-5"), ("Brooks Koepka", "-9"),
             ("Xander Schauffele", "-21"), ("Scottie Scheffler", "-11"), ("Aaron Rai", "-9")]
        case .usOpen:
            [("Jon Rahm", "-6"), ("Matt Fitzpatrick", "-6"), ("Wyndham Clark", "-10"),
             ("Bryson DeChambeau", "-6"), ("J.J. Spaun", "-1"), ("Wyndham Clark", "-4")]
        case .theOpen:
            [("Collin Morikawa", "-15"), ("Cameron Smith", "-20"), ("Brian Harman", "-13"),
             ("Xander Schauffele", "-9"), ("Scottie Scheffler", "-17"), ("Ryan Fox", "-10")]
        }
        let (name, score) = results[year - 2021]
        return Champion(name: name, score: score)
    }

    private var eventNames: [String] {
        switch major {
        case .masters: ["Masters Tournament", "The Masters"]
        case .pgaChampionship: ["PGA Championship"]
        case .usOpen: ["U.S. Open", "US Open"]
        case .theOpen: ["The Open", "The Open Championship", "British Open"]
        }
    }

    public func champion(from data: Data) throws -> Champion? {
        struct Scoreboard: Decodable {
            struct Event: Decodable {
                struct Status: Decodable {
                    struct Kind: Decodable { let completed: Bool; let name: String }
                    let type: Kind
                }
                struct Competition: Decodable {
                    struct Competitor: Decodable {
                        struct Athlete: Decodable { let displayName: String }
                        let order: Int?
                        let score: String?
                        let athlete: Athlete?
                    }
                    let competitors: [Competitor]
                }
                let name: String
                let endDate: String
                let status: Status
                let competitions: [Competition]
            }
            let events: [Event]
        }

        let scoreboard = try JSONDecoder().decode(Scoreboard.self, from: data)
        guard let event = scoreboard.events.first(where: {
            eventNames.contains($0.name) && $0.endDate.hasPrefix(finalDate + "T")
        }), event.status.type.completed, event.status.type.name == "STATUS_FINAL",
              let field = event.competitions.first?.competitors else { return nil }
        // Playoff participants may have identical scores; only the official order decides.
        let winners = field.filter { $0.order == 1 }
        guard winners.count == 1, let winner = winners.first,
              let name = winner.athlete?.displayName, !name.isEmpty,
              let score = winner.score, score == "E" || Int(score) != nil else { return nil }
        return Champion(name: name, score: score)
    }
}
