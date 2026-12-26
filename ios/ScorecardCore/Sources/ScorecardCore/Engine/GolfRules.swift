import Foundation

public struct GolfMutationResult: Equatable, Sendable {
    public let changed: Bool
    public let carriedIn100: Bool
    public let loweredPutts: Bool

    public init(changed: Bool, carriedIn100: Bool = false, loweredPutts: Bool = false) {
        self.changed = changed
        self.carriedIn100 = carriedIn100
        self.loweredPutts = loweredPutts
    }
}

public enum GolfPenaltyMutationStatus: Equatable, Sendable {
    case changed
    case noMarker
    case holeFull
    case counterClamped
    case invalidHole
    case invalidEvent
}

public enum GolfRules {
    public enum HoleMove: Equatable {
        case stay, askFairway, move
    }

    public static func holeMove(in round: GolfRound, to target: Int, prompted: Set<Int>) -> HoleMove {
        let hole = round.currentHole
        guard (0..<round.holeCount).contains(target), target != hole else { return .stay }
        let score = round.players[round.currentPlayer].score
        if !prompted.contains(hole), [4, 5].contains(round.par[hole]),
           score.isEntered(hole: hole), score.fairways[hole] == .none {
            return .askFairway
        }
        return .move
    }

    @discardableResult
    public static func seedHoleAtPar(_ score: inout GolfPlayerScore, hole: Int, par: Int) -> Bool {
        guard hole >= 0, hole < score.in100.count, par >= 3,
              score.in100[hole] == 0, score.out100[hole] == 0 else {
            return false
        }
        score.putts[hole] = 2
        score.in100[hole] = 2
        score.out100[hole] = par - 2
        return true
    }

    @discardableResult
    public static func incrementCounter(
        _ score: inout GolfPlayerScore,
        hole: Int,
        field: GolfField
    ) -> GolfMutationResult {
        guard hole >= 0, hole < score.putts.count else { return GolfMutationResult(changed: false) }
        switch field {
        case .putts:
            guard score.putts[hole] < GolfLimits.maxCounter,
                  score.in100[hole] < GolfLimits.maxCounter else {
                return GolfMutationResult(changed: false)
            }
            score.putts[hole] += 1
            let carried = score.putts[hole] > score.in100[hole]
            if carried { score.in100[hole] = score.putts[hole] }
            return GolfMutationResult(changed: true, carriedIn100: carried)
        case .in100:
            guard score.in100[hole] < GolfLimits.maxCounter else {
                return GolfMutationResult(changed: false)
            }
            score.in100[hole] += 1
            return GolfMutationResult(changed: true)
        case .out100:
            guard score.out100[hole] < GolfLimits.maxCounter else {
                return GolfMutationResult(changed: false)
            }
            score.out100[hole] += 1
            return GolfMutationResult(changed: true)
        }
    }

    @discardableResult
    public static func decrementCounter(
        _ score: inout GolfPlayerScore,
        hole: Int,
        field: GolfField
    ) -> GolfMutationResult {
        guard hole >= 0, hole < score.putts.count else { return GolfMutationResult(changed: false) }
        switch field {
        case .putts:
            guard score.putts[hole] > 0 else { return GolfMutationResult(changed: false) }
            score.putts[hole] -= 1
            return GolfMutationResult(changed: true)
        case .in100:
            guard score.in100[hole] > 0 else { return GolfMutationResult(changed: false) }
            score.in100[hole] -= 1
            let lowered = score.putts[hole] > score.in100[hole]
            if lowered { score.putts[hole] = score.in100[hole] }
            return GolfMutationResult(changed: true, loweredPutts: lowered)
        case .out100:
            guard score.out100[hole] > 0 else { return GolfMutationResult(changed: false) }
            score.out100[hole] -= 1
            return GolfMutationResult(changed: true)
        }
    }

    public static func counterValue(_ score: GolfPlayerScore, hole: Int, field: GolfField) -> Int {
        guard hole >= 0, hole < score.putts.count else { return 0 }
        switch field {
        case .putts: return score.putts[hole]
        case .in100: return score.in100[hole]
        case .out100: return score.out100[hole]
        }
    }

    /// The shots that carry penalty marks. A counter cannot be set below them.
    public static func minimumCounter(_ score: GolfPlayerScore, hole: Int, field: GolfField) -> Int {
        let marked = score.penalties(hole: hole, field: field).count
        // A marked putt is also an In 100 shot.
        return field == .in100 ? marked + score.penalties(hole: hole, field: .putts).count : marked
    }

    /// Same result as repeated increment or decrement, so the Putts / In 100 link applies.
    @discardableResult
    public static func setCounter(
        _ score: inout GolfPlayerScore,
        hole: Int,
        field: GolfField,
        to value: Int
    ) -> Bool {
        var current = counterValue(score, hole: hole, field: field)
        let target = max(value, min(minimumCounter(score, hole: hole, field: field), current))
        var changed = false
        while current != target {
            let result = current < target
                ? incrementCounter(&score, hole: hole, field: field)
                : decrementCounter(&score, hole: hole, field: field)
            guard result.changed else { break }
            changed = true
            current = counterValue(score, hole: hole, field: field)
        }
        return changed
    }

    @discardableResult
    public static func appendPenalty(
        _ score: inout GolfPlayerScore,
        hole: Int,
        field: GolfField,
        kind: GolfPenaltyKind
    ) -> GolfPenaltyMutationStatus {
        guard hole >= 0, hole < score.penalties.count else { return .invalidHole }
        guard field != .putts else { return .invalidEvent }
        guard score.penalties[hole].count < GolfLimits.maxPenaltiesPerHole else { return .holeFull }
        let result = incrementCounter(&score, hole: hole, field: field)
        guard result.changed else { return .counterClamped }
        score.penalties[hole].append(GolfPenaltyEvent(field: field, kind: kind))
        return .changed
    }

    @discardableResult
    public static func removeLatestPenalty(
        _ score: inout GolfPlayerScore,
        hole: Int,
        field: GolfField
    ) -> GolfPenaltyMutationStatus {
        guard hole >= 0, hole < score.penalties.count else { return .invalidHole }
        guard let index = score.penalties[hole].lastIndex(where: { $0.field == field }) else {
            return .noMarker
        }
        let mutation: GolfMutationResult
        if field == .putts && score.putts[hole] == score.in100[hole] {
            mutation = decrementCounter(&score, hole: hole, field: .in100)
        } else if field == .putts {
            mutation = decrementCounter(&score, hole: hole, field: .putts)
            if mutation.changed && !decrementCounter(&score, hole: hole, field: .in100).changed {
                _ = incrementCounter(&score, hole: hole, field: .putts)
                return .counterClamped
            }
        } else {
            mutation = decrementCounter(&score, hole: hole, field: field)
        }
        guard mutation.changed else { return .counterClamped }
        score.penalties[hole].remove(at: index)
        return .changed
    }

    /// Mirrors X4 Pro left-button / minus semantics: removes the latest penalty marker on `field` if present,
    /// otherwise decrements the counter.
    @discardableResult
    public static func subtractOrUndoPenalty(
        _ score: inout GolfPlayerScore,
        hole: Int,
        field: GolfField
    ) -> Bool {
        if removeLatestPenalty(&score, hole: hole, field: field) == .changed {
            return true
        }
        return decrementCounter(&score, hole: hole, field: field).changed
    }

    public static func firstEnabledPlayer(in round: GolfRound) -> Int? {
        round.players.firstIndex(where: \.isEnabled)
    }

    public static func nextEnabledPlayer(in round: GolfRound, after player: Int) -> Int? {
        guard player >= 0, player < round.players.count else { return firstEnabledPlayer(in: round) }
        for offset in 1...round.players.count {
            let candidate = (player + offset) % round.players.count
            if round.players[candidate].isEnabled { return candidate }
        }
        return nil
    }

    public static func previousEnabledPlayer(in round: GolfRound, before player: Int) -> Int? {
        guard player >= 0, player < round.players.count else { return firstEnabledPlayer(in: round) }
        for offset in 1...round.players.count {
            let candidate = (player + round.players.count - offset) % round.players.count
            if round.players[candidate].isEnabled { return candidate }
        }
        return nil
    }

    public static func isFinalCommit(_ round: GolfRound) -> Bool {
        guard round.holeCount > 0, round.currentHole == round.holeCount - 1,
              let next = nextEnabledPlayer(in: round, after: round.currentPlayer) else {
            return false
        }
        return next <= round.currentPlayer
    }

    @discardableResult
    public static func advanceTurn(_ round: inout GolfRound) -> Bool {
        guard round.holeCount > 0, round.holeCount <= GolfLimits.maxHoles,
              let first = firstEnabledPlayer(in: round) else { return false }
        if round.currentHole >= round.holeCount { round.currentHole = 0 }
        if round.currentPlayer >= round.players.count || !round.players[round.currentPlayer].isEnabled {
            round.currentPlayer = first
            return true
        }
        guard let next = nextEnabledPlayer(in: round, after: round.currentPlayer) else { return false }
        let wrapped = next <= round.currentPlayer
        round.currentPlayer = next
        if wrapped {
            round.currentHole = (round.currentHole + 1) % round.holeCount
        }
        return true
    }

    @discardableResult
    public static func retreatTurn(_ round: inout GolfRound) -> Bool {
        guard round.holeCount > 0, round.holeCount <= GolfLimits.maxHoles,
              let first = firstEnabledPlayer(in: round) else { return false }
        if round.currentHole >= round.holeCount { round.currentHole = 0 }
        if round.currentPlayer >= round.players.count || !round.players[round.currentPlayer].isEnabled {
            round.currentPlayer = first
            return true
        }
        let wrapped = round.currentPlayer == first
        guard let previous = previousEnabledPlayer(in: round, before: round.currentPlayer) else { return false }
        round.currentPlayer = previous
        if wrapped {
            round.currentHole = (round.currentHole + round.holeCount - 1) % round.holeCount
        }
        return true
    }

    @discardableResult
    public static func disablePlayer(_ round: inout GolfRound, slot: Int) -> Bool {
        guard slot >= 0, slot < round.players.count, round.players[slot].isEnabled else { return false }
        round.players[slot].tee = ""
        round.players[slot].yards = Array(repeating: 0, count: round.holeCount)
        round.players[slot].score = GolfPlayerScore(holeCount: round.holeCount)
        return true
    }

    /// Creates a fresh `GolfRound` from a course, chosen nines (1 or 2 indices), and enabled player configs.
    public static func makeRound(
        course: GolfCourse,
        frontNineIndex: Int,
        backNineIndex: Int?,
        playerConfigs: [(name: String, tee: String)],
        dateYmd: UInt16 = GolfDateCodec.today()
    ) -> GolfRound {
        let selectedNines = backNineIndex.map { [frontNineIndex, $0] } ?? [frontNineIndex]
        let holeCount = selectedNines.count * GolfLimits.holesPerNine
        var par: [Int] = []
        var si: [Int] = []
        var hasSi = true
        var nineNames: [String] = []
        for idx in selectedNines {
            let nine = course.nines[idx]
            nineNames.append(nine.name)
            par.append(contentsOf: nine.par)
            if nine.hasSi && nine.si.count == GolfLimits.holesPerNine {
                si.append(contentsOf: nine.si)
            } else {
                hasSi = false
                si.append(contentsOf: Array(repeating: 0, count: GolfLimits.holesPerNine))
            }
        }
        if !hasSi {
            si = Array(repeating: 0, count: holeCount)
        }

        var players: [GolfPlayer] = []
        for slot in 0..<GolfLimits.maxPlayers {
            if slot < playerConfigs.count {
                let cfg = playerConfigs[slot]
                let trimmedName = cfg.name.trimmingCharacters(in: .whitespacesAndNewlines)
                let finalName = trimmedName.isEmpty ? GolfLimits.defaultPlayerNames[slot] : trimmedName
                let teeName = cfg.tee.isEmpty ? course.defaultTeeName : cfg.tee
                var yards: [Int] = []
                if let tee = course.tee(named: teeName), tee.hasYards {
                    for idx in selectedNines {
                        if idx < tee.yards.count && tee.yards[idx].count == GolfLimits.holesPerNine {
                            yards.append(contentsOf: tee.yards[idx])
                        } else {
                            yards.append(contentsOf: Array(repeating: 0, count: GolfLimits.holesPerNine))
                        }
                    }
                } else {
                    yards = Array(repeating: 0, count: holeCount)
                }
                players.append(GolfPlayer(name: finalName, tee: teeName, yards: yards, holeCount: holeCount))
            } else {
                players.append(GolfPlayer(name: GolfLimits.defaultPlayerNames[slot], tee: "", holeCount: holeCount))
            }
        }

        let packedNines: [UInt8] = [
            UInt8(frontNineIndex),
            backNineIndex.map { UInt8($0) } ?? GolfLimits.noNine,
        ]
        return GolfRound(
            courseName: course.name,
            dateYmd: dateYmd,
            holeCount: holeCount,
            currentHole: 0,
            currentPlayer: 0,
            nines: packedNines,
            nineNames: nineNames,
            par: par,
            si: si,
            hasSi: hasSi,
            players: players
        )
    }
}
