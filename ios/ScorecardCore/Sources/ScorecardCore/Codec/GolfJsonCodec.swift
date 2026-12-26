import Foundation

public enum GolfJsonError: Error, LocalizedError, Equatable, Sendable {
    case invalidJson
    case unsupportedVersion(Int)
    case invalidMetadata(String)
    case invalidArrayLength(String)
    case invalidPlayerCount
    case invalidCourse(String)

    public var errorDescription: String? {
        switch self {
        case .invalidJson: return "Invalid JSON document"
        case .unsupportedVersion(let v): return "Unsupported file version \(v)"
        case .invalidMetadata(let msg): return "Invalid metadata: \(msg)"
        case .invalidArrayLength(let msg): return "Invalid array length: \(msg)"
        case .invalidPlayerCount: return "Round must contain 4 player slots (with at least 1 enabled)"
        case .invalidCourse(let msg): return "Invalid course: \(msg)"
        }
    }
}

public enum GolfJsonCodec {
    public static func encodeRoundV6(_ round: GolfRound, includeCursor: Bool = false) throws -> Data {
        let holeCount = round.holeCount
        var doc: [String: Any] = [
            "v": 6,
            "course": round.courseName,
            "holes": holeCount,
            "hasSi": round.hasSi,
            "par": Array(round.par.prefix(holeCount)),
            "si": Array(round.si.prefix(holeCount)),
        ]
        if let dateStr = GolfDateCodec.format(round.dateYmd) {
            doc["date"] = dateStr
        } else {
            doc["date"] = NSNull()
        }
        let ninesCount = holeCount / GolfLimits.holesPerNine
        if ninesCount == 1 || ninesCount == 2 {
            doc["nines"] = (0..<ninesCount).map { Int(round.nines[$0]) }
        }
        if includeCursor {
            doc["currentHole"] = round.currentHole
            doc["currentPlayer"] = round.currentPlayer
        }

        var encodedPlayers: [[String: Any]] = []
        for slot in 0..<GolfLimits.maxPlayers {
            let player = slot < round.players.count
                ? round.players[slot]
                : GolfPlayer(name: GolfLimits.defaultPlayerNames[slot], tee: "", holeCount: holeCount)
            let disabled = !player.isEnabled
            let zeros = Array(repeating: 0, count: holeCount)
            let fairways: [Int] = disabled ? zeros : (0..<holeCount).map { player.score.fairways[$0] == .hit ? 1 : 0 }
            let answered: [Int] = disabled ? zeros : (0..<holeCount).map { player.score.fairways[$0] != .none ? 1 : 0 }
            let bunkers: [Int] = disabled ? zeros : (0..<holeCount).map { player.score.bunkers[$0] ? 1 : 0 }
            let penalties: [[[Int]]] = (0..<holeCount).map { hole in
                if disabled { return [] }
                return player.score.penalties[hole].prefix(GolfLimits.maxPenaltiesPerHole).map {
                    [$0.field.rawValue, $0.kind.rawValue]
                }
            }
            encodedPlayers.append([
                "name": player.name,
                "tee": player.tee,
                "yards": disabled ? zeros : Array(player.yards.prefix(holeCount)),
                "putts": disabled ? zeros : Array(player.score.putts.prefix(holeCount)),
                "in100": disabled ? zeros : Array(player.score.in100.prefix(holeCount)),
                "out100": disabled ? zeros : Array(player.score.out100.prefix(holeCount)),
                "fairways": fairways,
                "fairwaysAnswered": answered,
                "bunkers": bunkers,
                "penalties": penalties,
            ])
        }
        doc["players"] = encodedPlayers

        return try JSONSerialization.data(withJSONObject: doc, options: [.sortedKeys])
    }

    public static func decodeRound(_ data: Data, filename: String? = nil) throws -> GolfRound {
        guard let raw = try? JSONSerialization.jsonObject(with: data),
              let doc = raw as? [String: Any] else {
            throw GolfJsonError.invalidJson
        }
        guard let version = doc["v"] as? Int else {
            throw GolfJsonError.invalidMetadata("missing version")
        }
        guard version >= 2 && version <= 6 else {
            throw GolfJsonError.unsupportedVersion(version)
        }
        guard let courseName = doc["course"] as? String, !courseName.isEmpty else {
            throw GolfJsonError.invalidMetadata("course")
        }
        guard let holeCount = doc["holes"] as? Int, holeCount == 9 || holeCount == 18 else {
            throw GolfJsonError.invalidMetadata("holes")
        }

        var dateYmd: UInt16 = 0
        if let dateStr = doc["date"] as? String {
            guard let parsed = GolfDateCodec.parse(dateStr) else {
                throw GolfJsonError.invalidMetadata("date")
            }
            dateYmd = parsed
        } else if let dateVal = doc["date"], !(dateVal is NSNull) {
            throw GolfJsonError.invalidMetadata("date")
        }

        var nines: [UInt8] = [0, holeCount == 9 ? GolfLimits.noNine : 1]
        if let rawNines = doc["nines"] {
            guard let arr = rawNines as? [Int], arr.count == holeCount / 9 else {
                throw GolfJsonError.invalidMetadata("nines")
            }
            for (idx, val) in arr.enumerated() {
                guard val >= 0 && val < GolfLimits.maxNines else {
                    throw GolfJsonError.invalidMetadata("nines range")
                }
                nines[idx] = UInt8(val)
            }
            if holeCount == 18 && nines[0] == nines[1] {
                throw GolfJsonError.invalidMetadata("duplicate nines")
            }
        }

        guard let par = intArray(doc["par"], count: holeCount, max: 6) else {
            throw GolfJsonError.invalidArrayLength("par")
        }
        let hasPar = par.allSatisfy { $0 >= 3 && $0 <= 6 }

        var hasSi = false
        var si = Array(repeating: 0, count: holeCount)
        var players: [GolfPlayer] = []

        if version >= 4 {
            guard let siFlag = doc["hasSi"] as? Bool else {
                throw GolfJsonError.invalidMetadata("hasSi")
            }
            hasSi = siFlag
            guard let decodedSi = intArray(doc["si"], count: holeCount, max: 18) else {
                throw GolfJsonError.invalidArrayLength("si")
            }
            si = decodedSi
            guard let rawPlayers = doc["players"] as? [[String: Any]], rawPlayers.count == GolfLimits.maxPlayers else {
                throw GolfJsonError.invalidPlayerCount
            }
            for rawPlayer in rawPlayers {
                players.append(try decodePlayer(rawPlayer, version: version, holeCount: holeCount, par: par, hasPar: hasPar))
            }
        } else {
            let legacyTee = (doc["tees"] as? String).flatMap { $0.isEmpty ? nil : $0 } ?? "Blue"
            guard let putts = intArray(doc["putts"], count: holeCount, max: GolfLimits.maxCounter),
                  let in100 = intArray(doc["in100"], count: holeCount, max: GolfLimits.maxCounter),
                  let out100 = intArray(doc["out100"], count: holeCount, max: GolfLimits.maxCounter) else {
                throw GolfJsonError.invalidArrayLength("legacy score arrays")
            }
            let yards = intArray(doc["yards"], count: holeCount, max: Int(UInt16.max)) ?? Array(repeating: 0, count: holeCount)
            var p0 = GolfPlayer(name: GolfLimits.defaultPlayerNames[0], tee: legacyTee, yards: yards, holeCount: holeCount)
            p0.score.putts = putts
            p0.score.in100 = in100
            p0.score.out100 = out100
            if version == 3, let rawPenalties = doc["penalties"] {
                p0.score.penalties = try decodePenalties(rawPenalties, holeCount: holeCount)
            }
            players.append(p0)
            for slot in 1..<GolfLimits.maxPlayers {
                players.append(GolfPlayer(name: GolfLimits.defaultPlayerNames[slot], tee: "", holeCount: holeCount))
            }
        }

        guard let firstEnabled = players.firstIndex(where: \.isEnabled) else {
            throw GolfJsonError.invalidPlayerCount
        }
        let currentHole = (doc["currentHole"] as? Int).map { max(0, min($0, holeCount - 1)) } ?? 0
        let rawCurrentPlayer = doc["currentPlayer"] as? Int
        let currentPlayer = rawCurrentPlayer.flatMap {
            $0 >= 0 && $0 < players.count && players[$0].isEnabled ? $0 : nil
        } ?? firstEnabled

        return GolfRound(
            courseName: courseName,
            dateYmd: dateYmd,
            holeCount: holeCount,
            currentHole: currentHole,
            currentPlayer: currentPlayer,
            nines: nines,
            par: par,
            si: si,
            hasSi: hasSi,
            players: players,
            filename: filename
        )
    }

    public static func decodeCourse(_ data: Data) throws -> GolfCourse {
        guard let raw = try? JSONSerialization.jsonObject(with: data),
              let doc = raw as? [String: Any] else {
            throw GolfJsonError.invalidJson
        }
        guard let version = doc["v"] as? Int, version == 2 else {
            throw GolfJsonError.invalidCourse("Course file version must be 2")
        }
        guard let name = doc["name"] as? String, !name.isEmpty, name.count < 40,
              !name.contains("\n"), !name.contains("\r") else {
            throw GolfJsonError.invalidCourse("Invalid course name")
        }
        let mapsDir = doc["maps"] as? String
        guard let rawNines = doc["nines"] as? [[String: Any]],
              rawNines.count >= 1, rawNines.count <= GolfLimits.maxNines else {
            throw GolfJsonError.invalidCourse("Course must have 1 to 4 nines")
        }

        var nines: [GolfCourseNine] = []
        var seenNineNames = Set<String>()
        for rawNine in rawNines {
            guard let nineName = rawNine["name"] as? String, !nineName.isEmpty,
                  !seenNineNames.contains(nineName) else {
                throw GolfJsonError.invalidCourse("Invalid or duplicate nine name")
            }
            seenNineNames.insert(nineName)
            guard let par = intArray(rawNine["par"], count: GolfLimits.holesPerNine, min: 3, max: 6) else {
                throw GolfJsonError.invalidCourse("Par must be 9 integers between 3 and 6")
            }
            var si: [Int] = []
            var hasSi = false
            if let rawSi = rawNine["si"] {
                let maxSi = rawNines.count == 1 ? 9 : 18
                guard let parsedSi = intArray(rawSi, count: GolfLimits.holesPerNine, min: 1, max: maxSi),
                      Set(parsedSi).count == GolfLimits.holesPerNine else {
                    throw GolfJsonError.invalidCourse("Invalid stroke index")
                }
                si = parsedSi
                hasSi = true
            }
            nines.append(GolfCourseNine(name: nineName, par: par, si: si, hasSi: hasSi))
        }

        var tees: [GolfCourseTee] = []
        if let rawTees = doc["tees"] as? [[String: Any]] {
            guard rawTees.count <= GolfLimits.maxTees else {
                throw GolfJsonError.invalidCourse("Too many tees")
            }
            var seenTees = Set<String>()
            for rawTee in rawTees {
                guard let teeName = rawTee["name"] as? String, !teeName.isEmpty,
                      !teeName.contains(","), !seenTees.contains(teeName) else {
                    throw GolfJsonError.invalidCourse("Invalid or duplicate tee name")
                }
                seenTees.insert(teeName)
                var hasYards = false
                var yards: [[Int]] = []
                if let rawYards = rawTee["yards"] as? [[Any]] {
                    guard rawYards.count == nines.count else {
                        throw GolfJsonError.invalidCourse("Yardage array must match nine count")
                    }
                    for nineYards in rawYards {
                        guard let parsed = intArray(nineYards, count: GolfLimits.holesPerNine, min: 1, max: 999) else {
                            throw GolfJsonError.invalidCourse("Yardages must be 1..999")
                        }
                        yards.append(parsed)
                    }
                    hasYards = true
                }
                tees.append(GolfCourseTee(name: teeName, hasYards: hasYards, yards: yards))
            }
        }
        if tees.isEmpty {
            tees = [GolfCourseTee(name: "Blue"), GolfCourseTee(name: "White")]
        }
        tees.sort { a, b in
            let ya = a.totalYards(for: Array(0..<nines.count))
            let yb = b.totalYards(for: Array(0..<nines.count))
            if ya != yb { return ya > yb }
            return a.name.localizedCaseInsensitiveCompare(b.name) == .orderedAscending
        }
        return GolfCourse(name: name, mapsDir: mapsDir, nines: nines, tees: tees, isBuiltIn: false)
    }

    public static func encodeCourseV2(_ course: GolfCourse) throws -> Data {
        var doc: [String: Any] = [
            "v": 2,
            "name": course.name,
            "nines": course.nines.map { nine -> [String: Any] in
                var entry: [String: Any] = ["name": nine.name, "par": nine.par]
                if nine.hasSi && nine.si.count == GolfLimits.holesPerNine {
                    entry["si"] = nine.si
                }
                return entry
            },
            "tees": course.tees.map { tee -> [String: Any] in
                var entry: [String: Any] = ["name": tee.name]
                if tee.hasYards && tee.yards.count == course.nines.count {
                    entry["yards"] = tee.yards
                }
                return entry
            },
        ]
        if let mapsDir = course.mapsDir, !mapsDir.isEmpty {
            doc["maps"] = mapsDir
        }
        return try JSONSerialization.data(withJSONObject: doc, options: [.sortedKeys])
    }

    private static func decodePlayer(
        _ object: [String: Any],
        version: Int,
        holeCount: Int,
        par: [Int],
        hasPar: Bool
    ) throws -> GolfPlayer {
        guard let name = object["name"] as? String, !name.isEmpty,
              let tee = object["tee"] as? String else {
            throw GolfJsonError.invalidMetadata("player name/tee")
        }
        guard let yards = intArray(object["yards"], count: holeCount, max: Int(UInt16.max)),
              let putts = intArray(object["putts"], count: holeCount, max: GolfLimits.maxCounter),
              let in100 = intArray(object["in100"], count: holeCount, max: GolfLimits.maxCounter),
              let out100 = intArray(object["out100"], count: holeCount, max: GolfLimits.maxCounter) else {
            throw GolfJsonError.invalidArrayLength("player hole arrays")
        }
        let penalties = try decodePenalties(object["penalties"], holeCount: holeCount)
        let rawFairways: [Int]
        if let fw = object["fairways"] {
            guard let parsed = intArray(fw, count: holeCount, max: 1) else {
                throw GolfJsonError.invalidArrayLength("fairways")
            }
            rawFairways = parsed
        } else {
            rawFairways = Array(repeating: 0, count: holeCount)
        }
        let rawAnswered: [Int]?
        if let ans = object["fairwaysAnswered"] {
            guard let parsed = intArray(ans, count: holeCount, max: 1) else {
                throw GolfJsonError.invalidArrayLength("fairwaysAnswered")
            }
            rawAnswered = parsed
        } else {
            rawAnswered = nil
        }
        let rawBunkers: [Int]
        if let bnk = object["bunkers"] {
            guard let parsed = intArray(bnk, count: holeCount, max: 1) else {
                throw GolfJsonError.invalidArrayLength("bunkers")
            }
            rawBunkers = parsed
        } else {
            rawBunkers = Array(repeating: 0, count: holeCount)
        }

        var player = GolfPlayer(name: name, tee: tee, yards: yards, holeCount: holeCount)
        player.score.putts = putts
        player.score.in100 = in100
        player.score.out100 = out100
        player.score.penalties = penalties
        player.score.bunkers = rawBunkers.map { $0 != 0 }

        var fairwayStates = Array(repeating: GolfFairwayState.none, count: holeCount)
        for hole in 0..<holeCount {
            let hit = rawFairways[hole] != 0
            if let rawAnswered {
                fairwayStates[hole] = rawAnswered[hole] != 0 ? (hit ? .hit : .missed) : .none
            } else {
                let eligible = !hasPar || par[hole] == 4 || par[hole] == 5
                let entered = in100[hole] != 0 || out100[hole] != 0
                if hit {
                    fairwayStates[hole] = .hit
                } else if !tee.isEmpty && eligible && entered && version >= 5 {
                    fairwayStates[hole] = .missed
                }
            }
        }
        player.score.fairways = fairwayStates
        return player
    }

    private static func decodePenalties(_ raw: Any?, holeCount: Int) throws -> [[GolfPenaltyEvent]] {
        guard let holes = raw as? [Any], holes.count == holeCount else {
            throw GolfJsonError.invalidArrayLength("penalties")
        }
        var result: [[GolfPenaltyEvent]] = []
        for holeItem in holes {
            guard let pairs = holeItem as? [[Int]] else {
                throw GolfJsonError.invalidArrayLength("penalty hole events")
            }
            var events: [GolfPenaltyEvent] = []
            for pair in pairs {
                guard pair.count == 2,
                      let field = GolfField(rawValue: pair[0]),
                      let kind = GolfPenaltyKind(rawValue: pair[1]) else {
                    throw GolfJsonError.invalidMetadata("penalty event")
                }
                events.append(GolfPenaltyEvent(field: field, kind: kind))
            }
            result.append(events)
        }
        return result
    }

    private static func intArray(_ raw: Any?, count: Int, min: Int = 0, max: Int) -> [Int]? {
        guard let arr = raw as? [Any], arr.count == count else { return nil }
        var output: [Int] = []
        output.reserveCapacity(count)
        for item in arr {
            guard let num = item as? Int, num >= min, num <= max else { return nil }
            output.append(num)
        }
        return output
    }
}
