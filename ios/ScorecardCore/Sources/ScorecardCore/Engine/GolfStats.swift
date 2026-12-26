import Foundation

public struct GolfWorstHole: Equatable, Sendable {
    public let hole: Int
    public let toPar: Int

    public init(hole: Int, toPar: Int) {
        self.hole = hole
        self.toPar = toPar
    }
}

public struct GolfCareerTally: Equatable, Sendable {
    public var rounds = 0
    public var parRounds = 0
    public var strokes = 0
    public var parTotal = 0
    public var toParTotal = 0
    /// 0: eagle+ (<= -2), 1: birdie (-1), 2: par (0), 3: bogey (+1), 4: double (+2), 5: triple+ (>= +3)
    public var distribution = Array(repeating: 0, count: 6)
    /// Strokes & hole counts for par 3 / par 4 / par 5
    public var parStrokes = Array(repeating: 0, count: 3)
    public var parHoles = Array(repeating: 0, count: 3)
    public var scrambles = 0
    public var scrambleChances = 0
    public var sandSaves = 0
    public var sandSaveChances = 0
    public var puttsOnGir = 0
    public var girHoles = 0
    public var threePuttHoles = 0
    public var holesPlayed = 0
    public var lowestRound = 0
    public var lowestCourse = ""
    public var lowestNine = 0
    public var fewestPutts = 0
    public var mostPars = 0
    public var longestBogeyFreeRun = 0

    public init() {}
}

public struct GolfTrendSummary: Equatable, Sendable {
    public var complete18Rounds = 0
    public var averageScore: Double?
    public var bestScore: Int?
    public var averagePutts: Double?
    public var firPercent: Int?
    public var girPercent: Int?
    public var recentScores: [(date: String, course: String, score: Int, toPar: Int?)] = []

    public static func == (lhs: GolfTrendSummary, rhs: GolfTrendSummary) -> Bool {
        lhs.complete18Rounds == rhs.complete18Rounds &&
            lhs.averageScore == rhs.averageScore &&
            lhs.bestScore == rhs.bestScore &&
            lhs.averagePutts == rhs.averagePutts &&
            lhs.firPercent == rhs.firPercent &&
            lhs.girPercent == rhs.girPercent &&
            lhs.recentScores.count == rhs.recentScores.count &&
            zip(lhs.recentScores, rhs.recentScores).allSatisfy {
                $0.date == $1.date && $0.course == $1.course && $0.score == $1.score && $0.toPar == $1.toPar
            }
    }
}

public enum GolfStats {
    public static func holesInRound(_ round: GolfRound) -> Int {
        min(round.holeCount, GolfLimits.maxHoles)
    }

    public static func hasPar(_ round: GolfRound) -> Bool {
        let count = holesInRound(round)
        guard count > 0, round.par.count >= count else { return false }
        return (0..<count).allSatisfy { round.par[$0] >= 3 && round.par[$0] <= 6 }
    }

    public static func holeScore(_ round: GolfRound, _ score: GolfPlayerScore, hole: Int) -> Int {
        guard hole >= 0, hole < holesInRound(round) else { return 0 }
        return score.in100[hole] + score.out100[hole] + score.penaltyStrokes(hole: hole)
    }

    public static func longGame(_ round: GolfRound, _ score: GolfPlayerScore, hole: Int) -> Int {
        guard hole >= 0, hole < holesInRound(round), score.isEntered(hole: hole) else { return 0 }
        return score.out100[hole]
    }

    public static func score(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { sum, hole in
            score.isEntered(hole: hole) ? sum + holeScore(round, score, hole: hole) : sum
        }
    }

    public static func parTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { sum, hole in
            score.isEntered(hole: hole) ? sum + round.par[hole] : sum
        }
    }

    public static func toPar(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { sum, hole in
            guard score.isEntered(hole: hole), round.par[hole] != 0 else { return sum }
            return sum + (holeScore(round, score, hole: hole) - round.par[hole])
        }
    }

    public static func formatToPar(_ value: Int) -> String {
        if value == 0 { return "E" }
        return value > 0 ? "+\(value)" : "\(value)"
    }

    public static func toParWords(_ value: Int) -> String {
        if value == 0 { return "Even" }
        return value > 0 ? "\(value) over" : "\(-value) under"
    }

    /// Yardage for one card row: nil unless every enabled player has the same known distance on every hole.
    public static func sharedYards(_ round: GolfRound) -> [Int]? {
        let count = holesInRound(round)
        let slots = round.enabledPlayerSlots
        guard count > 0, let first = slots.first else { return nil }
        let yards = Array(round.players[first].yards.prefix(count))
        guard yards.count == count, yards.allSatisfy({ $0 > 0 }),
              slots.allSatisfy({ Array(round.players[$0].yards.prefix(count)) == yards }) else { return nil }
        return yards
    }

    public static func thru(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter { score.isEntered(hole: $0) }.count
    }

    public static func puttsTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { sum, hole in
            score.isEntered(hole: hole) ? sum + score.putts[hole] : sum
        }
    }

    public static func in100Total(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { sum, hole in
            score.isEntered(hole: hole) ? sum + score.in100[hole] : sum
        }
    }

    public static func shortTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        in100Total(round, score) - puttsTotal(round, score)
    }

    public static func longTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { sum, hole in
            score.isEntered(hole: hole) ? sum + longGame(round, score, hole: hole) : sum
        }
    }

    public static func hazardsTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { $0 + score.hazards(hole: $1) }
    }

    public static func obsTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).reduce(0) { $0 + score.obs(hole: $1) }
    }

    public static func penaltyTotal(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        hazardsTotal(round, score) + obsTotal(round, score) * 2
    }

    public static func onePutts(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter { score.isEntered(hole: $0) && score.putts[$0] == 1 }.count
    }

    public static func threePutts(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter { score.isEntered(hole: $0) && score.putts[$0] >= 3 }.count
    }

    public static func worstHoles(_ round: GolfRound, _ score: GolfPlayerScore, limit: Int = 3) -> [GolfWorstHole] {
        guard limit > 0 else { return [] }
        var result: [GolfWorstHole] = []
        for hole in 0..<holesInRound(round) {
            guard score.isEntered(hole: hole), round.par[hole] != 0 else { continue }
            let candidate = GolfWorstHole(hole: hole, toPar: holeScore(round, score, hole: hole) - round.par[hole])
            if result.count < limit {
                result.append(candidate)
            } else if let last = result.last, candidate.toPar > last.toPar {
                result[limit - 1] = candidate
            } else {
                continue
            }
            // Stable insertion order (earliest hole breaks ties), matching GolfStats.cpp.
            var pos = result.count - 1
            while pos > 0 && result[pos - 1].toPar < result[pos].toPar {
                result.swapAt(pos, pos - 1)
                pos -= 1
            }
        }
        return result
    }

    public static func greenInRegulation(_ round: GolfRound, _ score: GolfPlayerScore, hole: Int) -> Bool {
        guard hole >= 0, hole < holesInRound(round), score.isEntered(hole: hole),
              round.par[hole] >= 3, round.par[hole] <= 5 else { return false }
        let strokesToGreen = holeScore(round, score, hole: hole) - score.putts[hole]
        return strokesToGreen <= round.par[hole] - 2
    }

    public static func greensInRegulation(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter { greenInRegulation(round, score, hole: $0) }.count
    }

    public static func greensEligible(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter {
            score.isEntered(hole: $0) && round.par[$0] >= 3 && round.par[$0] <= 5
        }.count
    }

    public static func fairwayEligible(_ round: GolfRound, hole: Int) -> Bool {
        hole >= 0 && hole < holesInRound(round) && (!hasPar(round) || round.par[hole] == 4 || round.par[hole] == 5)
    }

    public static func fairwaysHit(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter { score.isEntered(hole: $0) && score.fairways[$0] == .hit }.count
    }

    public static func fairwaysAnswered(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        guard hasPar(round) else { return 0 }
        return (0..<holesInRound(round)).filter {
            score.isEntered(hole: $0) && fairwayEligible(round, hole: $0) && score.fairways[$0] != .none
        }.count
    }

    public static func fairwaysEligible(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        guard hasPar(round) else { return 0 }
        return (0..<holesInRound(round)).filter {
            score.isEntered(hole: $0) && (round.par[$0] == 4 || round.par[$0] == 5)
        }.count
    }

    public static func nearestPercent(made: Int, total: Int) -> Int {
        guard total > 0 else { return 0 }
        return (200 * made + total) / (2 * total)
    }

    public static func scoreVsPar(_ round: GolfRound, _ score: GolfPlayerScore, hole: Int) -> Int {
        guard hole >= 0, hole < holesInRound(round), score.isEntered(hole: hole),
              round.par[hole] >= 3, round.par[hole] <= 6 else { return 0 }
        return holeScore(round, score, hole: hole) - round.par[hole]
    }

    public static func scrambleChances(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter {
            score.isEntered(hole: $0) && round.par[$0] >= 3 && round.par[$0] <= 5 &&
                !greenInRegulation(round, score, hole: $0)
        }.count
    }

    public static func scrambles(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter {
            score.isEntered(hole: $0) && round.par[$0] >= 3 && round.par[$0] <= 5 &&
                !greenInRegulation(round, score, hole: $0) &&
                holeScore(round, score, hole: $0) <= round.par[$0]
        }.count
    }

    public static func sandSaveChances(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter { score.isEntered(hole: $0) && score.bunkers[$0] }.count
    }

    public static func sandSaves(_ round: GolfRound, _ score: GolfPlayerScore) -> Int {
        (0..<holesInRound(round)).filter {
            score.isEntered(hole: $0) && score.bunkers[$0] &&
                round.par[$0] >= 3 && round.par[$0] <= 6 &&
                holeScore(round, score, hole: $0) <= round.par[$0]
        }.count
    }

    public static func foldCareerRound(_ round: GolfRound, slot: Int, into tally: inout GolfCareerTally) {
        guard round.holeCount == 18, slot >= 0, slot < round.players.count else { return }
        let player = round.players[slot]
        guard player.isEnabled else { return }
        let s = player.score
        guard thru(round, s) == 18 else { return }

        tally.rounds += 1
        let gross = score(round, s)
        tally.strokes += gross
        tally.parTotal += parTotal(round, s)
        if hasPar(round) {
            tally.parRounds += 1
            tally.toParTotal += toPar(round, s)
        }

        var roundPars = 0
        for hole in 0..<18 {
            if s.isEntered(hole: hole), round.par[hole] >= 3, round.par[hole] <= 6 {
                let d = scoreVsPar(round, s, hole: hole)
                let bucket: Int
                if d <= -2 { bucket = 0 }
                else if d == -1 { bucket = 1 }
                else if d == 0 { bucket = 2 }
                else if d == 1 { bucket = 3 }
                else if d == 2 { bucket = 4 }
                else { bucket = 5 }
                tally.distribution[bucket] += 1
                if d == 0 { roundPars += 1 }
            }
            if s.isEntered(hole: hole), round.par[hole] >= 3, round.par[hole] <= 5 {
                let t = round.par[hole] - 3
                tally.parStrokes[t] += holeScore(round, s, hole: hole)
                tally.parHoles[t] += 1
            }
            if s.isEntered(hole: hole) {
                tally.holesPlayed += 1
                if s.putts[hole] >= 3 { tally.threePuttHoles += 1 }
                if greenInRegulation(round, s, hole: hole) {
                    tally.puttsOnGir += s.putts[hole]
                    tally.girHoles += 1
                }
            }
        }
        tally.mostPars = max(tally.mostPars, roundPars)
        tally.scrambles += scrambles(round, s)
        tally.scrambleChances += scrambleChances(round, s)
        tally.sandSaves += sandSaves(round, s)
        tally.sandSaveChances += sandSaveChances(round, s)

        var run = 0
        for hole in 0..<18 {
            if s.isEntered(hole: hole) && scoreVsPar(round, s, hole: hole) <= 0 {
                run += 1
                tally.longestBogeyFreeRun = max(tally.longestBogeyFreeRun, run)
            } else {
                run = 0
            }
        }

        if tally.lowestRound == 0 || gross < tally.lowestRound {
            tally.lowestRound = gross
            tally.lowestCourse = round.courseName
        }
        let putts = puttsTotal(round, s)
        if tally.fewestPutts == 0 || putts < tally.fewestPutts {
            tally.fewestPutts = putts
        }
        for start in [0, 9] {
            let nineTotal = (start..<(start + 9)).reduce(0) { $0 + holeScore(round, s, hole: $1) }
            if nineTotal > 0 && (tally.lowestNine == 0 || nineTotal < tally.lowestNine) {
                tally.lowestNine = nineTotal
            }
        }
    }

    public static func trendSummary(rounds: [(round: GolfRound, slot: Int)]) -> GolfTrendSummary {
        var summary = GolfTrendSummary()
        var scoreSum = 0
        var puttsSum = 0
        var firMade = 0
        var firTotal = 0
        var girMade = 0
        var girTotal = 0

        for item in rounds {
            let r = item.round
            let slot = item.slot
            guard r.holeCount == 18, slot >= 0, slot < r.players.count, r.players[slot].isEnabled else { continue }
            let s = r.players[slot].score
            guard thru(r, s) == 18 else { continue }
            let gross = score(r, s)
            summary.complete18Rounds += 1
            scoreSum += gross
            puttsSum += puttsTotal(r, s)
            if let best = summary.bestScore {
                summary.bestScore = min(best, gross)
            } else {
                summary.bestScore = gross
            }
            firMade += fairwaysHit(r, s)
            firTotal += fairwaysAnswered(r, s)
            girMade += greensInRegulation(r, s)
            girTotal += greensEligible(r, s)
            if summary.recentScores.count < 10 {
                summary.recentScores.append((
                    date: r.dateString ?? "Undated",
                    course: r.courseName,
                    score: gross,
                    toPar: hasPar(r) ? toPar(r, s) : nil
                ))
            }
        }
        if summary.complete18Rounds > 0 {
            summary.averageScore = Double(scoreSum) / Double(summary.complete18Rounds)
            summary.averagePutts = Double(puttsSum) / Double(summary.complete18Rounds)
        }
        if firTotal > 0 {
            summary.firPercent = nearestPercent(made: firMade, total: firTotal)
        }
        if girTotal > 0 {
            summary.girPercent = nearestPercent(made: girMade, total: girTotal)
        }
        return summary
    }
}
