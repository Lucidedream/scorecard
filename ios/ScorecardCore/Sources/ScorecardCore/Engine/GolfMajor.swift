import Foundation

public enum GolfMajor: CaseIterable, Sendable {
    case masters, pgaChampionship, usOpen, theOpen

    public struct Venue: Sendable {
        public let course: String
        public let location: String
    }

    public struct Tournament: Sendable {
        public enum Status: Equatable, Sendable {
            case countdown(days: Int)
            case round(Int)

            public var isTournamentWeek: Bool {
                switch self {
                case .countdown(let days): days <= 7
                case .round: true
                }
            }
        }

        public let openingDay: Date
        public let finalDay: Date
        public let venue: Venue?
        public let status: Status
    }

    public func currentOrNext(on date: Date, timeZone: TimeZone = .current) -> Tournament? {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = timeZone
        let today = calendar.startOfDay(for: date)
        let year = calendar.component(.year, from: today)
        for season in year...(year + 1) {
            guard let sunday = finalRound(year: season, calendar: calendar), sunday >= today,
                  let thursday = calendar.date(byAdding: .day, value: -3, to: sunday),
                  let days = calendar.dateComponents([.day], from: today, to: thursday).day else { continue }
            return Tournament(openingDay: thursday, finalDay: sunday, venue: venue(year: season),
                              status: days > 0 ? .countdown(days: days) : .round(1 - days))
        }
        return nil
    }

    public func recentFinal(on date: Date, timeZone: TimeZone = .current) -> MajorFinal? {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = timeZone
        let today = calendar.startOfDay(for: date)
        let year = calendar.component(.year, from: today)
        guard let sunday = finalRound(year: year, calendar: calendar),
              let days = calendar.dateComponents([.day], from: sunday, to: today).day,
              (1...3).contains(days) else { return nil }
        let month = calendar.component(.month, from: sunday)
        let day = calendar.component(.day, from: sunday)
        // Local Monday can still be Sunday afternoon at the course.
        calendar.timeZone = TimeZone(identifier: self == .theOpen ? "Europe/London" : "America/Los_Angeles") ?? timeZone
        guard let cutoff = calendar.date(from: DateComponents(year: year, month: month, day: day + 1)),
              date >= cutoff else { return nil }
        return scheduledFinal(year: year)
    }

    public func scheduledFinal(year: Int) -> MajorFinal? {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = .gmt
        guard let date = finalRound(year: year, calendar: calendar),
              let day = GolfDateCodec.format(GolfDateCodec.today(calendar: calendar, now: date)) else { return nil }
        return MajorFinal(major: self, finalDate: day, venue: venue(year: year))
    }

    // A round stores a calendar day, not a timestamp. Match its Monday–Sunday week without a time zone shift.
    static func week(containing ymd: UInt16) -> GolfMajor? {
        guard let parts = GolfDateCodec.decode(ymd) else { return nil }
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = .gmt
        let components = DateComponents(year: parts.year, month: parts.month, day: parts.day)
        guard let date = calendar.date(from: components) else { return nil }
        let daysToSunday = (8 - calendar.component(.weekday, from: date)) % 7
        guard let sunday = calendar.date(byAdding: .day, value: daysToSunday, to: date) else { return nil }
        return allCases.first { $0.finalRound(year: parts.year, calendar: calendar) == sunday }
    }

    public static func closest(to date: Date, timeZone: TimeZone = .current) -> GolfMajor {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = timeZone
        let today = calendar.startOfDay(for: date)
        let year = calendar.component(.year, from: today)
        var closest = GolfMajor.masters
        var bestDistance = Int.max

        for season in (year - 1)...(year + 1) {
            for major in allCases {
                guard let sunday = major.finalRound(year: season, calendar: calendar),
                      let daysToSunday = calendar.dateComponents([.day], from: today, to: sunday).day else { continue }
                // Distance to the nearest day of Thursday–Sunday, preferring the upcoming event on ties.
                let distance = max(0, -daysToSunday, daysToSunday - 3)
                if distance <= bestDistance {
                    bestDistance = distance
                    closest = major
                }
            }
        }
        return closest
    }

    // Only show published hosts. A projected date doesn't imply a course rotation.
    private func venue(year: Int) -> Venue? {
        switch (self, year) {
        case (.masters, _):
            Venue(course: "Augusta National Golf Club", location: "Augusta, Georgia")

        case (.pgaChampionship, 2024):
            Venue(course: "Valhalla Golf Club", location: "Louisville, Kentucky")
        case (.pgaChampionship, 2025):
            Venue(course: "Quail Hollow Club", location: "Charlotte, North Carolina")
        case (.pgaChampionship, 2026):
            Venue(course: "Aronimink Golf Club", location: "Newtown Square, Pennsylvania")
        case (.pgaChampionship, 2027), (.pgaChampionship, 2034):
            Venue(course: "Fields Ranch East at PGA Frisco", location: "Frisco, Texas")
        case (.pgaChampionship, 2028):
            Venue(course: "The Olympic Club, Lake Course", location: "San Francisco, California")
        case (.pgaChampionship, 2029), (.usOpen, 2046):
            Venue(course: "Baltusrol Golf Club, Lower Course", location: "Springfield, New Jersey")
        case (.pgaChampionship, 2030):
            Venue(course: "Congressional Country Club, Blue Course", location: "Bethesda, Maryland")
        case (.pgaChampionship, 2021), (.pgaChampionship, 2031):
            Venue(course: "The Ocean Course", location: "Kiawah Island, South Carolina")
        case (.pgaChampionship, 2022), (.pgaChampionship, 2032):
            Venue(course: "Southern Hills Country Club", location: "Tulsa, Oklahoma")
        case (.pgaChampionship, 2033):
            Venue(course: "Bethpage Black", location: "Farmingdale, New York")
        case (.pgaChampionship, 2023), (.pgaChampionship, 2035):
            Venue(course: "Oak Hill Country Club, East Course", location: "Rochester, New York")

        case (.usOpen, 2021):
            Venue(course: "Torrey Pines, South Course", location: "San Diego, California")
        case (.usOpen, 2026), (.usOpen, 2036):
            Venue(course: "Shinnecock Hills Golf Club", location: "Southampton, New York")
        case (.usOpen, 2027), (.usOpen, 2032), (.usOpen, 2037), (.usOpen, 2044):
            Venue(course: "Pebble Beach Golf Links", location: "Pebble Beach, California")
        case (.usOpen, 2028):
            Venue(course: "Winged Foot Golf Club, West Course", location: "Mamaroneck, New York")
        case (.usOpen, 2024), (.usOpen, 2029), (.usOpen, 2035), (.usOpen, 2041), (.usOpen, 2047):
            Venue(course: "Pinehurst No. 2", location: "Pinehurst, North Carolina")
        case (.usOpen, 2030), (.usOpen, 2040), (.usOpen, 2050):
            Venue(course: "Merion Golf Club, East Course", location: "Ardmore, Pennsylvania")
        case (.usOpen, 2031):
            Venue(course: "The Riviera Country Club", location: "Pacific Palisades, California")
        case (.usOpen, 2025), (.usOpen, 2033), (.usOpen, 2042), (.usOpen, 2049):
            Venue(course: "Oakmont Country Club", location: "Oakmont, Pennsylvania")
        case (.usOpen, 2034), (.usOpen, 2051):
            Venue(course: "Oakland Hills Country Club, South Course", location: "Bloomfield Hills, Michigan")
        case (.usOpen, 2022), (.usOpen, 2038):
            Venue(course: "The Country Club", location: "Brookline, Massachusetts")
        case (.usOpen, 2023), (.usOpen, 2039):
            Venue(course: "Los Angeles Country Club, North Course", location: "Los Angeles, California")
        case (.usOpen, 2045):
            Venue(course: "Inverness Club", location: "Toledo, Ohio")

        case (.theOpen, 2021):
            Venue(course: "Royal St George’s", location: "Sandwich, England")
        case (.theOpen, 2023):
            Venue(course: "Royal Liverpool", location: "Hoylake, England")
        case (.theOpen, 2024):
            Venue(course: "Royal Troon", location: "Troon, Scotland")
        case (.theOpen, 2025):
            Venue(course: "Royal Portrush", location: "Portrush, Northern Ireland")
        case (.theOpen, 2026):
            Venue(course: "Royal Birkdale Golf Club", location: "Southport, England")
        case (.theOpen, 2022), (.theOpen, 2027):
            Venue(course: "Old Course", location: "St Andrews, Scotland")
        case (.theOpen, 2028):
            Venue(course: "Royal Lytham & St Annes", location: "Lytham St Annes, England")
        case (.theOpen, 2029):
            Venue(course: "Carnoustie Championship Course", location: "Carnoustie, Scotland")
        default:
            nil
        }
    }

    // Project the usual final Sunday on or after each anchor, with published exceptions.
    private func finalRound(year: Int, calendar: Calendar) -> Date? {
        if self == .theOpen && year == 2020 { return nil }
        guard let anchor = calendar.date(from: finalRoundAnchor(year: year)) else { return nil }
        let offset = (8 - calendar.component(.weekday, from: anchor)) % 7
        return calendar.date(byAdding: .day, value: offset, to: anchor)
    }

    private func finalRoundAnchor(year: Int) -> DateComponents {
        switch self {
        case .masters where year == 2020:
            return DateComponents(year: year, month: 11, day: 15)
        case .masters:
            return DateComponents(year: year, month: 4, day: 8)
        case .pgaChampionship where year == 2020:
            return DateComponents(year: year, month: 8, day: 9)
        case .pgaChampionship where year == 2016:
            return DateComponents(year: year, month: 7, day: 31)
        case .pgaChampionship where year <= 2018:
            let anchor = year <= 2006 && year != 2005 ? 15 : 10
            return DateComponents(year: year, month: 8, day: anchor)
        case .pgaChampionship:
            return DateComponents(year: year, month: 5, day: 17)
        case .usOpen where year == 2020:
            return DateComponents(year: year, month: 9, day: 20)
        case .usOpen:
            return DateComponents(year: year, month: 6, day: 15)
        case .theOpen where year == 2028:
            // The R&A moved the championship to avoid the Los Angeles Olympics.
            return DateComponents(year: year, month: 8, day: 6)
        case .theOpen:
            return DateComponents(year: year, month: 7, day: 17)
        }
    }
}
